#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "chatwindow.h"

#include <QDebug>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <QFileInfo>
#include <QPushButton>
#include <QList>
#include <QTimer>
#include <QCheckBox>
#include <QSettings>
#include <QDateTime>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QUrl>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <QRegularExpression>
#include <QInputDialog>


static bool rsLooksLikeUuidV4(const QString &value)
{
    static const QRegularExpression re(
        "^[0-9a-f]{8}-[0-9a-f]{4}-[46][0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$",
        QRegularExpression::CaseInsensitiveOption
    );

    return re.match(value.trimmed()).hasMatch();
}

static bool rsDecryptRunSpaceKeyFile(const QByteArray &fileData, const QString &passphrase, QString *outKey, QString *outError)
{
    if (outKey) outKey->clear();
    if (outError) outError->clear();

    QString asText = QString::fromUtf8(fileData).trimmed();
    if (rsLooksLikeUuidV4(asText)) {
        if (outKey) *outKey = asText;
        return true;
    }

    if (fileData.size() < 4 + 16 + 12 + 17) {
        if (outError) *outError = "Invalid or corrupted .key file.";
        return false;
    }

    const unsigned char magic[4] = {0x52, 0x53, 0x4b, 0x31}; // RSK1
    if (static_cast<unsigned char>(fileData[0]) != magic[0] ||
        static_cast<unsigned char>(fileData[1]) != magic[1] ||
        static_cast<unsigned char>(fileData[2]) != magic[2] ||
        static_cast<unsigned char>(fileData[3]) != magic[3]) {
        if (outError) *outError = "Not a valid RunSpace .key file.";
        return false;
    }

    QByteArray salt = fileData.mid(4, 16);
    QByteArray iv = fileData.mid(20, 12);
    QByteArray cipherAndTag = fileData.mid(32);

    if (cipherAndTag.size() <= 16) {
        if (outError) *outError = "Invalid encrypted key payload.";
        return false;
    }

    QByteArray cipher = cipherAndTag.left(cipherAndTag.size() - 16);
    QByteArray tag = cipherAndTag.right(16);

    QByteArray pass = passphrase.toUtf8();
    QByteArray key(32, Qt::Uninitialized);

    if (PKCS5_PBKDF2_HMAC(
            pass.constData(),
            pass.size(),
            reinterpret_cast<const unsigned char *>(salt.constData()),
            salt.size(),
            100000,
            EVP_sha256(),
            key.size(),
            reinterpret_cast<unsigned char *>(key.data())) != 1) {
        if (outError) *outError = "Could not derive encryption key.";
        return false;
    }

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) {
        if (outError) *outError = "Could not create decrypt context.";
        return false;
    }

    QByteArray plain(cipher.size() + 16, Qt::Uninitialized);
    int outLen1 = 0;
    int outLen2 = 0;
    bool ok = true;

    ok = ok && EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1;
    ok = ok && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, iv.size(), nullptr) == 1;
    ok = ok && EVP_DecryptInit_ex(
        ctx,
        nullptr,
        nullptr,
        reinterpret_cast<const unsigned char *>(key.constData()),
        reinterpret_cast<const unsigned char *>(iv.constData())) == 1;

    ok = ok && EVP_DecryptUpdate(
        ctx,
        reinterpret_cast<unsigned char *>(plain.data()),
        &outLen1,
        reinterpret_cast<const unsigned char *>(cipher.constData()),
        cipher.size()) == 1;

    ok = ok && EVP_CIPHER_CTX_ctrl(
        ctx,
        EVP_CTRL_GCM_SET_TAG,
        tag.size(),
        const_cast<char *>(tag.constData())) == 1;

    ok = ok && EVP_DecryptFinal_ex(
        ctx,
        reinterpret_cast<unsigned char *>(plain.data()) + outLen1,
        &outLen2) == 1;

    EVP_CIPHER_CTX_free(ctx);

    if (!ok) {
        if (outError) *outError = "Wrong passphrase or corrupted .key file.";
        return false;
    }

    plain.resize(outLen1 + outLen2);
    QString accountKey = QString::fromUtf8(plain).trimmed();

    if (!rsLooksLikeUuidV4(accountKey)) {
        if (outError) *outError = "Decrypted key is not a valid account key.";
        return false;
    }

    if (outKey) *outKey = accountKey;
    return true;
}


MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , apiClient(new ApiClient(this))
{
    ui->setupUi(this);

    auto *rememberMeCheckBox = new QCheckBox("Stay signed in for 30 days", ui->keyLoginPage);
    rememberMeCheckBox->setObjectName("rememberMeCheckBox");
    rememberMeCheckBox->setCursor(Qt::PointingHandCursor);
    rememberMeCheckBox->setFocusPolicy(Qt::NoFocus);

    int loginButtonIndex = ui->keyLoginLayout->indexOf(ui->loginKeyButton);
    if (loginButtonIndex >= 0) {
        ui->keyLoginLayout->insertWidget(loginButtonIndex, rememberMeCheckBox);
    }

    ui->passwordModeButton->hide();
    ui->registerModeButton->hide();
    ui->keyModeButton->hide();
    ui->backButton1->hide();
    ui->backButton2->hide();
    ui->backButton3->hide();
    ui->chooseKeyButton->hide();

    ui->keyTitleLabel->setText("Unlock RunSpace");
    ui->keyUsernameEdit->setPlaceholderText("UUID account key");
    ui->keyUsernameEdit->setEchoMode(QLineEdit::Password);
    ui->keyUsernameEdit->setClearButtonEnabled(true);
    ui->loginKeyButton->setText("Unlock");
    ui->keyFileLabel->setText("Enter your RunSpace UUID key. Password login and .key import are disabled.");

    setStyleSheet(R"(
        QMainWindow {
            background: #05070d;
        }

        QWidget#centralwidget {
            background: qlineargradient(
                x1:0, y1:0, x2:1, y2:1,
                stop:0 #05070d,
                stop:0.55 #07111f,
                stop:1 #02040a
            );
        }

        QLabel#brandLabel {
            color: #f8fafc;
            font-size: 34px;
            font-weight: 900;
            margin-top: 18px;
        }

        QLabel#taglineLabel,
        QLabel#statusLabel,
        QLabel#keyFileLabel,
        QLabel#versionLabel {
            color: #8fa3bd;
            font-size: 13px;
        }

        QLabel#loadingLabel {
            color: #2f81f7;
            font-size: 18px;
            font-weight: 900;
            min-width: 24px;
        }

        QLabel#pageTitleLabel,
        QLabel#registerTitleLabel,
        QLabel#keyTitleLabel {
            color: #f8fafc;
            font-size: 22px;
            font-weight: 800;
        }

        QLineEdit {
            background: #0b1624;
            color: #f8fafc;
            border: 1px solid #1f3a55;
            border-radius: 10px;
            padding: 10px 12px;
            font-size: 14px;
        }

        QLineEdit:focus {
            border: 1px solid #2f81f7;
            background: #0d1b2d;
        }

        QCheckBox#rememberMeCheckBox {
            color: #9fb3d1;
            font-size: 13px;
            font-weight: 500;
            spacing: 10px;
            padding: 4px 2px;
        }

        QCheckBox#rememberMeCheckBox:hover {
            color: #d7e3f5;
        }

        QCheckBox#rememberMeCheckBox::indicator {
            width: 34px;
            height: 18px;
            border-radius: 9px;
            border: 1px solid #253650;
            background: #0b1624;
            image: none;
        }

        QCheckBox#rememberMeCheckBox::indicator:hover {
            border: 1px solid #3b82f6;
            background: #10233a;
        }

        QCheckBox#rememberMeCheckBox::indicator:checked {
            background: #2563eb;
            border: 1px solid #58a6ff;
            image: none;
        }

        QCheckBox#rememberMeCheckBox::indicator:checked:hover {
            background: #2f81f7;
        }


        QPushButton {
            outline: none;
            background: #0f4c81;
            color: white;
            border: none;
            border-radius: 10px;
            padding: 10px;
            font-weight: 700;
            font-size: 14px;
        }

        QPushButton:hover {
            background: #1261a6;
        }

        QPushButton#passwordModeButton,
        QPushButton#keyModeButton,
        QPushButton#registerModeButton,
        QPushButton#backButton1,
        QPushButton#backButton2,
        QPushButton#backButton3,
        QPushButton#chooseKeyButton {
            background: #07111f;
            border: 1px solid #1f3a55;
        }

        QPushButton#passwordModeButton:hover,
        QPushButton#keyModeButton:hover,
        QPushButton#registerModeButton:hover,
        QPushButton#backButton1:hover,
        QPushButton#backButton2:hover,
        QPushButton#backButton3:hover,
        QPushButton#chooseKeyButton:hover {
            background: #10233a;
        }

        QPushButton#logoutButton {
            background: #2b1118;
            border: 1px solid #5f1f2f;
        }

        QPushButton#logoutButton:hover {
            background: #3a1721;
        }

        QLabel#dashboardTitleLabel {
            color: #f8fafc;
            font-size: 24px;
            font-weight: 900;
        }

        QLabel#dashboardSubLabel {
            color: #8fa3bd;
            font-size: 13px;
        }
    )");

    connect(ui->passwordModeButton, &QPushButton::clicked,
            this, &MainWindow::showPasswordLoginPage);

    connect(ui->keyModeButton, &QPushButton::clicked,
            this, &MainWindow::showKeyLoginPage);

    connect(ui->registerModeButton, &QPushButton::clicked,
            this, &MainWindow::showRegisterPage);

    connect(ui->backButton1, &QPushButton::clicked,
            this, &MainWindow::showWelcomePage);

    connect(ui->backButton2, &QPushButton::clicked,
            this, &MainWindow::showWelcomePage);

    connect(ui->backButton3, &QPushButton::clicked,
            this, &MainWindow::showWelcomePage);

    connect(ui->loginButton, &QPushButton::clicked,
            this, &MainWindow::handleLogin);

    connect(ui->registerButton, &QPushButton::clicked,
            this, &MainWindow::handleRegister);

    connect(ui->chooseKeyButton, &QPushButton::clicked,
            this, &MainWindow::handleChooseKeyFile);

    connect(ui->loginKeyButton, &QPushButton::clicked,
            this, &MainWindow::handleLoginWithKey);

    connect(apiClient, &ApiClient::loginSuccess,
            this, &MainWindow::onLoginSuccess);

    connect(apiClient, &ApiClient::loginFailed,
            this, &MainWindow::onLoginFailed);

    connect(apiClient, &ApiClient::registerSuccess,
            this, &MainWindow::onRegisterSuccess);

    connect(apiClient, &ApiClient::registerFailed,
            this, &MainWindow::onRegisterFailed);

    connect(apiClient, &ApiClient::requestFailed,
            this, &MainWindow::onRequestFailed);

    connect(apiClient, &ApiClient::meLoaded,
            this, &MainWindow::onMeLoaded);

    QList<QPushButton*> buttons = findChildren<QPushButton*>();
    for (QPushButton *button : buttons) {
        button->setFocusPolicy(Qt::NoFocus);
    }

    loadingTimer = new QTimer(this);
    connect(loadingTimer, &QTimer::timeout,
            this, &MainWindow::updateLoadingSpinner);

    QSettings authSettings("RunSpace", "RunSpaceQT");

    bool savedRememberMe = authSettings.value("auth/rememberMe", false).toBool();
    QString savedUsername = authSettings.value("auth/username", "").toString();

    if (!savedUsername.isEmpty()) {
        ui->loginUsernameEdit->setText(savedUsername);
    }

    if (auto *remember = findChild<QCheckBox*>("rememberMeCheckBox")) {
        remember->setChecked(savedRememberMe);
    }

    qint64 expiresAt = authSettings.value("auth/expiresAt", 0).toLongLong();
    QStringList savedCookies = authSettings.value("auth/cookies").toStringList();

    bool canTrySavedSession =
        savedRememberMe &&
        expiresAt > QDateTime::currentDateTimeUtc().toSecsSinceEpoch() &&
        !savedCookies.isEmpty();

    if (canTrySavedSession) {
        ui->statusLabel->setText("Checking saved session...");

        QList<QNetworkCookie> cookies;
        for (const QString &rawCookie : savedCookies) {
            const QList<QNetworkCookie> parsed = QNetworkCookie::parseCookies(rawCookie.toUtf8());
            for (const QNetworkCookie &cookie : parsed) {
                cookies.append(cookie);
            }
        }

        if (!cookies.isEmpty()) {
            apiClient->networkAccessManager()
                ->cookieJar()
                ->setCookiesFromUrl(cookies, QUrl("https://runspace.cloud/"));
        }

        QNetworkRequest request(QUrl("https://runspace.cloud/api/me"));
        QNetworkReply *reply = apiClient->networkAccessManager()->get(request);

        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            QByteArray body = reply->readAll();
            int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

            if (reply->error() == QNetworkReply::NoError && status >= 200 && status < 300) {
                QJsonObject obj = QJsonDocument::fromJson(body).object();
                ui->statusLabel->setText("Saved session found.");
                reply->deleteLater();
                onMeLoaded(obj);
                return;
            }

            QSettings settings("RunSpace", "RunSpaceQT");
            settings.remove("auth/cookies");
            settings.remove("auth/expiresAt");

            ui->statusLabel->setText("Saved session expired.");
            reply->deleteLater();
            showWelcomePage();
        });
    } else {
        showWelcomePage();
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::showWelcomePage()
{
    showKeyLoginPage();
}

void MainWindow::showPasswordLoginPage()
{
    showKeyLoginPage();
}

void MainWindow::showKeyLoginPage()
{
    ui->stackedWidget->setCurrentWidget(ui->keyLoginPage);
    ui->statusLabel->setText("Paste account key or import a .key file.");
}

void MainWindow::showRegisterPage()
{
    ui->stackedWidget->setCurrentWidget(ui->registerPage);
    ui->statusLabel->setText("Create account selected.");
}

void MainWindow::handleLogin()
{
    setLoading(ui->loginButton, "Logging in...");
    ui->statusLabel->setText("Logging in...");

    bool rememberMe = false;
    if (auto *remember = findChild<QCheckBox*>("rememberMeCheckBox")) {
        rememberMe = remember->isChecked();
    }

    apiClient->login(
        ui->loginUsernameEdit->text(),
        ui->loginPasswordEdit->text(),
        rememberMe
    );
}

void MainWindow::handleRegister()
{
    setLoading(ui->registerButton, "Creating account...");
    ui->statusLabel->setText("Creating account...");

    apiClient->registerUser(
        ui->registerUsernameEdit->text(),
        ui->registerEmailEdit->text(),
        ui->registerPasswordEdit->text()
    );
}

void MainWindow::handleChooseKeyFile()
{
    ui->statusLabel->setText("Only UUID account key login is supported.");
}

void MainWindow::handleLoginWithKey()
{
    QString accountKey = ui->keyUsernameEdit->text().trimmed();

    if (accountKey.isEmpty()) {
        ui->statusLabel->setText("Enter your UUID account key.");
        return;
    }

    if (!rsLooksLikeUuidV4(accountKey)) {
        ui->statusLabel->setText("Invalid UUID account key format.");
        return;
    }

    selectedKeyContent = accountKey;

    setLoading(ui->loginKeyButton, "Unlocking...");
    ui->statusLabel->setText("Unlocking RunSpace...");

    apiClient->loginWithKeyFile(QString(), selectedKeyContent);
}

void MainWindow::setLoading(QPushButton *button, const QString &text)
{
    if (!button) {
        return;
    }

    clearLoading();

    loadingButton = button;
    loadingButtonOriginalText = button->text();

    button->setEnabled(false);
    button->setText(text);

    loadingFrame = 0;
    ui->loadingLabel->setText("◐");
    loadingTimer->start(120);
}

void MainWindow::clearLoading()
{
    if (!loadingButton) {
        return;
    }

    loadingButton->setEnabled(true);
    loadingButton->setText(loadingButtonOriginalText);

    loadingButton = nullptr;
    loadingButtonOriginalText.clear();

    if (loadingTimer) {
        loadingTimer->stop();
    }

    ui->loadingLabel->setText("");
}

void MainWindow::updateLoadingSpinner()
{
    static const QStringList frames = {"◐", "◓", "◑", "◒"};

    ui->loadingLabel->setText(frames.at(loadingFrame % frames.size()));
    loadingFrame++;
}

void MainWindow::onLoginSuccess(QJsonObject data)
{
    clearLoading();

    const QString status = data.value("status").toString();

    if (status == "otp_required") {
        bool okPressed = false;
        QString code = QInputDialog::getText(
            this,
            "RunSpace 2FA",
            "Enter your 2FA code:",
            QLineEdit::Normal,
            "",
            &okPressed
        );

        if (!okPressed || code.trimmed().isEmpty()) {
            ui->statusLabel->setText("2FA required.");
            return;
        }

        setLoading(ui->loginKeyButton, "Verifying...");
        ui->statusLabel->setText("Verifying 2FA...");

        apiClient->loginWithKeyFile(QString(), selectedKeyContent, code.trimmed());
        return;
    }

    if (!status.isEmpty() && status != "ok") {
        ui->statusLabel->setText("Login failed: " + data.value("message").toString("Unexpected login response."));
        return;
    }

    bool rememberMe = false;
    if (auto *remember = findChild<QCheckBox*>("rememberMeCheckBox")) {
        rememberMe = remember->isChecked();
    }

    QString loginUsername = data.value("username").toString().trimmed();

    if (loginUsername.isEmpty() && data.value("user").isObject()) {
        loginUsername = data.value("user").toObject().value("username").toString().trimmed();
    }

    QSettings authSettings("RunSpace", "RunSpaceQT");
    authSettings.setValue("auth/rememberMe", rememberMe);

    if (!loginUsername.isEmpty()) {
        authSettings.setValue("auth/username", loginUsername);
    } else {
        authSettings.remove("auth/username");
    }

    if (rememberMe) {
        const QList<QNetworkCookie> cookies =
            apiClient->networkAccessManager()
                ->cookieJar()
                ->cookiesForUrl(QUrl("https://runspace.cloud/"));

        QStringList rawCookies;
        for (const QNetworkCookie &cookie : cookies) {
            rawCookies << QString::fromUtf8(cookie.toRawForm(QNetworkCookie::Full));
        }

        authSettings.setValue("auth/cookies", rawCookies);
        authSettings.setValue(
            "auth/expiresAt",
            QDateTime::currentDateTimeUtc().addDays(30).toSecsSinceEpoch()
        );
    } else {
        authSettings.remove("auth/cookies");
        authSettings.remove("auth/expiresAt");
    }

    Q_UNUSED(data);

    ui->statusLabel->setText("Loading account...");
    apiClient->getMe();

    qDebug() << "Login successful:" << data;
}

void MainWindow::onMeLoaded(QJsonObject data)
{
    ChatWindow *chatWindow = new ChatWindow(apiClient->networkAccessManager());
    chatWindow->setCurrentUser(data);
    chatWindow->registerDeviceKey();
    chatWindow->show();

    close();
}

void MainWindow::onLoginFailed(QString error)
{
    clearLoading();
    ui->statusLabel->setText("Login failed: " + error);
    qDebug() << "Login failed:" << error;
}

void MainWindow::onRegisterSuccess(QJsonObject data)
{
    clearLoading();
    Q_UNUSED(data);
    ui->statusLabel->setText("Account created.");
    qDebug() << "Register successful:" << data;
}

void MainWindow::onRegisterFailed(QString error)
{
    clearLoading();
    ui->statusLabel->setText("Register failed: " + error);
    qDebug() << "Register failed:" << error;
}

void MainWindow::onRequestFailed(QString error)
{
    clearLoading();
    ui->statusLabel->setText("Request failed: " + error);
    qDebug() << "Request failed:" << error;
}
