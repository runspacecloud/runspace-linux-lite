#include "chatwindow.h"
#include "ui_chatwindow.h"
#include "newconversationdialog.h"

#include <QtGui/QPainter>
#include <QtGui/QPaintEvent>
#include <QtGui/QPen>
#include <QtGui/QColor>
#include <QtCore/QVariantAnimation>
#include <QtCore/QEasingCurve>

#include <QApplication>
#include <QSettings>
#include <QFont>
#include <QFontMetrics>
#include <QWidget>
#include <QString>
#include <QIcon>

// RunSpace Appearance Runtime Helpers
static QString rsAccentHex(const QString &accent)
{
    if (accent == "purple") return "#9b7cff";
    if (accent == "green") return "#3fbf7f";
    if (accent == "orange") return "#f59e42";
    if (accent == "slate") return "#7d8ca3";
    if (accent == "red") return "#ef5d6c";
    return "#5865f2";
}


class RsSwitchButton : public QPushButton
{
public:
    explicit RsSwitchButton(QWidget *parent = nullptr)
        : QPushButton(parent)
    {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setText(QString());
        setFixedSize(58, 30);

        animation = new QVariantAnimation(this);
        animation->setDuration(170);
        animation->setEasingCurve(QEasingCurve::OutCubic);

        connect(animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            knobPosition = value.toReal();
            update();
        });

        connect(this, &QPushButton::toggled, this, [this](bool enabled) {
            animation->stop();
            animation->setStartValue(knobPosition);
            animation->setEndValue(enabled ? 1.0 : 0.0);
            animation->start();
        });
    }

    void setSwitchColors(
        const QString &accentHex,
        const QString &offBgHex,
        const QString &borderHex,
        const QString &knobHex
    ) {
        accentColor = QColor(accentHex);
        offColor = QColor(offBgHex);
        borderColor = QColor(borderHex);
        knobColor = QColor(knobHex);
        update();
    }

    void setAnimatedPosition(qreal value)
    {
        knobPosition = value;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QRectF track = rect().adjusted(1, 1, -1, -1);
        const QColor trackColor = isChecked() ? accentColor : offColor;
        const QColor trackBorder = isChecked() ? accentColor : borderColor;

        painter.setPen(QPen(trackBorder, 1));
        painter.setBrush(trackColor);
        painter.drawRoundedRect(track, track.height() / 2.0, track.height() / 2.0);

        const qreal knobSize = 22.0;
        const qreal margin = (height() - knobSize) / 2.0;
        const qreal minX = margin;
        const qreal maxX = width() - knobSize - margin;
        const qreal x = minX + (maxX - minX) * knobPosition;

        QRectF knob(x, margin, knobSize, knobSize);

        painter.setPen(Qt::NoPen);
        painter.setBrush(knobColor);
        painter.drawEllipse(knob);
    }

private:
    qreal knobPosition = 0.0;
    QVariantAnimation *animation = nullptr;

    QColor accentColor = QColor("#5865f2");
    QColor offColor = QColor("#0f1728");
    QColor borderColor = QColor("#2d3950");
    QColor knobColor = QColor("#ffffff");
};





static void rsApplyAppearanceSettings(QWidget *rootWidget = nullptr)
{
    QSettings settings("RunSpace", "RunSpaceQT");

    const QString theme = settings.value("appearance/theme", "dark").toString().toLower();
    const QString accent = rsAccentHex(settings.value("appearance/accent", "blue").toString().toLower());

    const bool light = theme == "light";

    const QString bg = light ? "#f4f6fb" : "#0b101c";
    const QString sidebar = light ? "#ffffff" : "#0f172a";
    const QString card = light ? "#ffffff" : "#151d2e";
    const QString card2 = light ? "#f8fafc" : "#111827";
    const QString input = light ? "#ffffff" : "#0f1728";
    const QString text = light ? "#141824" : "#f4f6fb";
    const QString muted = light ? "#5d6b82" : "#aebbd0";
    const QString border = light ? "#c9d2e3" : "#2d3950";
    const QString hover = light ? "#eef2f8" : "#1d293d";

    QPalette palette;
    palette.setColor(QPalette::Window, QColor(bg));
    palette.setColor(QPalette::WindowText, QColor(text));
    palette.setColor(QPalette::Base, QColor(input));
    palette.setColor(QPalette::AlternateBase, QColor(card2));
    palette.setColor(QPalette::Text, QColor(text));
    palette.setColor(QPalette::Button, QColor(card));
    palette.setColor(QPalette::ButtonText, QColor(text));
    palette.setColor(QPalette::Highlight, QColor(accent));
    palette.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    palette.setColor(QPalette::PlaceholderText, QColor(muted));
    qApp->setPalette(palette);

    const QString qss = QString(R"(
        QMainWindow,
        QWidget#centralWidget,
        QWidget#mainContent,
        QWidget#mainContentWidget,
        QWidget#contentHost {
            background: %1;
            color: %6;
        }

        QLabel {
            color: %6;
            background: transparent;
            border: none;
        }

        QWidget#conversationPanel,
        QWidget#sidebar,
        QWidget#leftPanel {
            background: %2;
            color: %6;
            border-right: 1px solid %8;
        }

        QLineEdit,
        QTextEdit,
        QPlainTextEdit,
        QComboBox {
            background: %5;
            color: %6;
            border: 1px solid %8;
            border-radius: 8px;
            padding: 8px 10px;
        }

        QLineEdit:focus,
        QTextEdit:focus,
        QPlainTextEdit:focus,
        QComboBox:focus {
            border-color: %9;
        }

        QPushButton {
            background: %3;
            color: %6;
            border: 1px solid %8;
            border-radius: 8px;
            padding: 8px 12px;
            font-weight: 700;
        }

        QPushButton:hover {
            background: %10;
            border-color: %9;
        }

        QPushButton:checked {
            background: %9;
            color: #ffffff;
            border-color: %9;
        }

        QListWidget,
        QListView {
            background: %2;
            color: %6;
            border: none;
            outline: none;
        }

        QListWidget QWidget,
        QListView QWidget {
            background: transparent;
            color: %6;
        }

        QListWidget::item,
        QListView::item {
            background: %3;
            color: %6;
            border-radius: 12px;
            margin: 4px 8px;
            padding: 8px;
        }

        QListWidget::item:selected,
        QListView::item:selected {
            background: %9;
            color: #ffffff;
        }

        QScrollArea {
            background: %1;
            border: none;
        }

        QScrollBar:vertical {
            background: transparent;
            width: 10px;
        }

        QScrollBar::handle:vertical {
            background: %7;
            border-radius: 5px;
            min-height: 36px;
        }

        QScrollBar::add-line:vertical,
        QScrollBar::sub-line:vertical {
            height: 0px;
        }
    )")
    .arg(bg)      // %1
    .arg(sidebar) // %2
    .arg(card)    // %3
    .arg(card2)   // %4
    .arg(input)   // %5
    .arg(text)    // %6
    .arg(muted)   // %7
    .arg(border)  // %8
    .arg(accent)  // %9
    .arg(hover);  // %10

    qApp->setStyleSheet(qss);

    if (rootWidget) {
        rootWidget->update();
    }
}

#include <QPushButton>
#include <functional>
#include <QPlainTextEdit>
#include <QAbstractButton>
#include <QListWidget>
#include <QWidget>
#include <QPainterPath>
#include <QPixmap>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QInputDialog>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QUrlQuery>
#include <QUrl>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QNetworkCookieJar>
#include <QNetworkCookie>
#include <QNetworkAccessManager>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QScrollBar>
#include <QTimer>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QUuid>
#include <QDateTime>
#include <QPointer>
#include <QByteArray>
#include <QPalette>
#include <QStyle>
#include <QButtonGroup>
#include <QSize>
#include <QProgressBar>
#include <QBoxLayout>
#include <QStringList>
#include <QJsonValue>
#include <QSizePolicy>
#include <QFrame>
#include <QAbstractItemView>
#include <QApplication>
#include <QSettings>
#include <QFont>
#include <QFontMetrics>
#include <QSlider>
#include <QComboBox>
#include <QRadioButton>
#include <QCheckBox>
#include <QLineEdit>
#include <QDesktopServices>
#include <QTextEdit>
#include <QSysInfo>

#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>
#include <openssl/err.h>
#include <openssl/x509.h>
#include <openssl/rand.h>

static QByteArray rsB64UrlDecode(QString value)
{
    value = value.trimmed();
    value.replace('-', '+');
    value.replace('_', '/');

    while (value.size() % 4 != 0) {
        value += '=';
    }

    return QByteArray::fromBase64(value.toUtf8());
}

static BIGNUM *rsJwkBn(const QJsonObject &jwk, const QString &name)
{
    QByteArray bytes = rsB64UrlDecode(jwk.value(name).toString());
    if (bytes.isEmpty()) return nullptr;

    return BN_bin2bn(
        reinterpret_cast<const unsigned char*>(bytes.constData()),
        bytes.size(),
        nullptr
    );
}

static QByteArray rsPbkdf2Sha256(const QString &passphrase, const QByteArray &salt, int iterations)
{
    QByteArray key;
    key.resize(32);

    QByteArray pass = passphrase.toUtf8();

    if (PKCS5_PBKDF2_HMAC(
            pass.constData(),
            pass.size(),
            reinterpret_cast<const unsigned char*>(salt.constData()),
            salt.size(),
            iterations,
            EVP_sha256(),
            key.size(),
            reinterpret_cast<unsigned char*>(key.data())
        ) != 1) {
        return {};
    }

    return key;
}

static QByteArray rsAesGcmDecryptBytes(const QByteArray &cipherAndTag, const QByteArray &key, const QByteArray &iv, bool *ok = nullptr)
{
    if (ok) *ok = false;

    if (cipherAndTag.size() <= 16 || key.size() != 32 || iv.isEmpty()) {
        return {};
    }

    QByteArray ciphertext = cipherAndTag.left(cipherAndTag.size() - 16);
    QByteArray tag = cipherAndTag.right(16);

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return {};

    QByteArray plaintext;
    plaintext.resize(ciphertext.size() + 16);

    int len = 0;
    int plaintextLen = 0;

    bool success =
        EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1 &&
        EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, iv.size(), nullptr) == 1 &&
        EVP_DecryptInit_ex(
            ctx,
            nullptr,
            nullptr,
            reinterpret_cast<const unsigned char*>(key.constData()),
            reinterpret_cast<const unsigned char*>(iv.constData())
        ) == 1 &&
        EVP_DecryptUpdate(
            ctx,
            reinterpret_cast<unsigned char*>(plaintext.data()),
            &len,
            reinterpret_cast<const unsigned char*>(ciphertext.constData()),
            ciphertext.size()
        ) == 1;

    if (success) {
        plaintextLen = len;

        success =
            EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, tag.size(), const_cast<char*>(tag.constData())) == 1 &&
            EVP_DecryptFinal_ex(
                ctx,
                reinterpret_cast<unsigned char*>(plaintext.data()) + plaintextLen,
                &len
            ) == 1;

        plaintextLen += len;
    }

    EVP_CIPHER_CTX_free(ctx);

    if (!success) return {};

    plaintext.resize(plaintextLen);
    if (ok) *ok = true;
    return plaintext;
}

static QString rsPemPrivateKeyFromJwkJson(const QByteArray &jwkJson)
{
    QJsonDocument doc = QJsonDocument::fromJson(jwkJson);
    if (!doc.isObject()) {
        qDebug() << "Account E2EE JWK parse failed";
        return {};
    }

    QJsonObject jwk = doc.object();

    RSA *rsa = RSA_new();
    if (!rsa) return {};

    BIGNUM *n = rsJwkBn(jwk, "n");
    BIGNUM *e = rsJwkBn(jwk, "e");
    BIGNUM *d = rsJwkBn(jwk, "d");

    if (!n || !e || !d || RSA_set0_key(rsa, n, e, d) != 1) {
        if (n) BN_free(n);
        if (e) BN_free(e);
        if (d) BN_free(d);
        RSA_free(rsa);
        return {};
    }

    n = e = d = nullptr;

    BIGNUM *p = rsJwkBn(jwk, "p");
    BIGNUM *q = rsJwkBn(jwk, "q");

    if (p && q) {
        if (RSA_set0_factors(rsa, p, q) != 1) {
            BN_free(p);
            BN_free(q);
            RSA_free(rsa);
            return {};
        }

        p = q = nullptr;
    }

    BIGNUM *dp = rsJwkBn(jwk, "dp");
    BIGNUM *dq = rsJwkBn(jwk, "dq");
    BIGNUM *qi = rsJwkBn(jwk, "qi");

    if (dp && dq && qi) {
        if (RSA_set0_crt_params(rsa, dp, dq, qi) != 1) {
            BN_free(dp);
            BN_free(dq);
            BN_free(qi);
            RSA_free(rsa);
            return {};
        }

        dp = dq = qi = nullptr;
    }

    EVP_PKEY *pkey = EVP_PKEY_new();
    if (!pkey || EVP_PKEY_assign_RSA(pkey, rsa) != 1) {
        if (pkey) EVP_PKEY_free(pkey);
        RSA_free(rsa);
        return {};
    }

    rsa = nullptr;

    BIO *bio = BIO_new(BIO_s_mem());
    if (!bio) {
        EVP_PKEY_free(pkey);
        return {};
    }

    if (!PEM_write_bio_PrivateKey(bio, pkey, nullptr, nullptr, 0, nullptr, nullptr)) {
        BIO_free(bio);
        EVP_PKEY_free(pkey);
        return {};
    }

    BUF_MEM *buffer = nullptr;
    BIO_get_mem_ptr(bio, &buffer);

    QString pem;
    if (buffer && buffer->data && buffer->length > 0) {
        pem = QString::fromUtf8(QByteArray(buffer->data, int(buffer->length))).trimmed() + "\n";
    }

    BIO_free(bio);
    EVP_PKEY_free(pkey);

    return pem;
}


ChatWindow::ChatWindow(QNetworkAccessManager *sharedManager, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::ChatWindow)
    , networkManager(sharedManager ? sharedManager : new QNetworkAccessManager(this))
{
    ui->setupUi(this);
    rsApplyAppearanceSettings(this);

    // Sidebar list should fill all available space until the account box.
    ui->conversationList->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->conversationList->setMinimumHeight(0);
    ui->conversationList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    ui->conversationList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->conversationList->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    if (ui->accountBox) {
        ui->accountBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }

    if (ui->conversationPanel && ui->conversationPanel->layout()) {
        auto *panelLayout = qobject_cast<QVBoxLayout*>(ui->conversationPanel->layout());
        if (panelLayout) {
            int listIndex = panelLayout->indexOf(ui->conversationList);
            int accountIndex = panelLayout->indexOf(ui->accountBox);

            if (listIndex >= 0) {
                panelLayout->setStretch(listIndex, 1);
            }

            if (accountIndex >= 0) {
                panelLayout->setStretch(accountIndex, 0);
            }
        }
    }


    for (QPushButton *button : findChildren<QPushButton*>()) {
        button->setFocusPolicy(Qt::NoFocus);
    }

    setupChatBubbleArea();
    ui->messageView->hide();
    ui->messageEdit->hide();
    ui->sendButton->hide();
    if (ui->chatHeaderLabel) {
        ui->chatHeaderLabel->setText("Your messages");

    ui->conversationList->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->conversationList->setMinimumHeight(0);
    ui->conversationList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    ui->conversationList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->conversationList->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    if (ui->accountBox) {
        ui->accountBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }

    }

    ui->mainContentLayout->setStretch(0, 0);
    ui->mainContentLayout->setStretch(1, 0);
    ui->mainContentLayout->setStretch(2, 1);
    ui->mainContentLayout->setStretch(3, 0);
    ui->mainContentLayout->setStretch(4, 0);

    ui->topContentSpacer->changeSize(20, 18, QSizePolicy::Minimum, QSizePolicy::Fixed);
    ui->bottomContentSpacer->changeSize(20, 12, QSizePolicy::Minimum, QSizePolicy::Fixed);

    ui->messageView->setStyleSheet(
        "background: #0b1220;"
        "color: #d7e3f5;"
        "border: none;"
        "font-size: 14px;"
        "padding: 18px;"
    );

    ui->messageEdit->setStyleSheet(
        "background: #111a2c;"
        "color: #ffffff;"
        "border: 1px solid #22314c;"
        "border-radius: 10px;"
        "padding: 10px;"
        "font-size: 14px;"
    );

    connect(ui->newMessageButton, &QPushButton::clicked,
            this, &ChatWindow::handleNewConversation);

    connect(ui->conversationList, &QListWidget::itemClicked,
            this, &ChatWindow::handleConversationSelected);

    connect(ui->sendButton, &QPushButton::clicked,
            this, &ChatWindow::handleSendMessage);

    connect(ui->messageEdit, &QLineEdit::returnPressed,
            this, &ChatWindow::handleSendMessage);

    connect(ui->settingsMiniButton, &QPushButton::clicked,
            this, &ChatWindow::showSettingsPage);

    setStyleSheet(R"(
        QMainWindow, QWidget#centralwidget {
            background: #0b1220;
        }

        QWidget#conversationPanel {
            background: #0b1220;
            border-right: 1px solid #182338;
        }

        QWidget#mainContent {
            background: #0b1220;
        }

        QLabel#messagesTitle {
            color: #ffffff;
            font-size: 17px;
            font-weight: 600;
        }

        QLabel#directMessagesLabel {
            color: #9fb3d1;
            font-size: 13px;
            font-weight: 600;
            letter-spacing: 1px;
        }

        QLabel#emptyConversationsLabel,
        QLabel#accountSubLabel,
        QLabel#emptySubLabel {
            color: #9fb3d1;
            font-size: 13px;
        }

        QLabel#usernameLabel {
            color: #ffffff;
            font-size: 13px;
            font-weight: 500;
        }

        QLabel#avatarLabel {
            background: #07111f;
            color: white;
            min-width: 44px;
            min-height: 44px;
            max-width: 44px;
            max-height: 44px;
            border-radius: 22px;
            border: 1px solid #2f81f7;
            font-weight: 600;
        }

        QLabel#emptyIconLabel {
            color: #4f7cff;
            font-size: 46px;
        }

        QLabel#emptyTitleLabel,
        QLabel#chatHeaderLabel {
            color: #ffffff;
            font-size: 20px;
            font-weight: 600;
            padding-bottom: 12px;
            border-bottom: 1px solid #182338;
        }

        QLineEdit#searchEdit {
            font-size: 14px;
            background: #111a2c;
            color: #ffffff;
            border: 1px solid #22314c;
            border-radius: 10px;
            padding: 10px;
        }

        QLineEdit#searchEdit:focus {
        }

        QListWidget#conversationList {
            background: transparent;
            color: #d7e3f5;
            border: none;
            font-size: 14px;
        }

        QListWidget#conversationList::item {
            padding: 4px;
            border-radius: 12px;
        }

        QListWidget#conversationList::item:selected {
            background: transparent;
            color: #ffffff;
        }



        QWidget#dmRow {
            background: #111a2c;
            border-radius: 14px;
        }

        QWidget#avatarBubble {
            background: #07111f;
            border: 1px solid #2f81f7;
            border-radius: 22px;
        }

        QLabel#avatarImage {
            background: transparent;
            color: white;
            font-size: 13px;
            font-weight: 500;
        }

        QLabel#dmName {
            color: #ffffff;
            font-size: 14px;
            font-weight: 500;
        }

        QLabel#dmPreview,
        QLabel#dmTime {
            color: #8fa3bd;
            font-size: 12px;
            font-weight: 400;
        }

        QPushButton {
            font-size: 14px;
            outline: none;
            background: #111a2c;
            color: #d7e3f5;
            border: 1px solid #22314c;
            border-radius: 10px;
            padding: 8px;
            font-weight: 500;
        }

        QPushButton:hover {
            background: #162238;
            color: #ffffff;
        }

        QPushButton#newMessageButton,
        QPushButton#settingsMiniButton {
            min-width: 30px;
            min-height: 30px;
            max-width: 30px;
            max-height: 30px;
        }

        QWidget#accountBox {
            background: #0f1728;
            border-top: 1px solid #182338;
        }

        QScrollBar:vertical {
            background: #0b1220;
            width: 10px;
            margin: 0px;
            border: none;
        }

        QScrollBar::handle:vertical {
            background: #22314c;
            min-height: 32px;
            border-radius: 5px;
        }

        QScrollBar::handle:vertical:hover {
            background: #2f4770;
        }

        QScrollBar::add-line:vertical,
        QScrollBar::sub-line:vertical {
            height: 0px;
            border: none;
            background: transparent;
        }

        QScrollBar::add-page:vertical,
        QScrollBar::sub-page:vertical {
            background: transparent;
        }

        QScrollBar:horizontal {
            background: #0b1220;
            height: 10px;
            margin: 0px;
            border: none;
        }

        QScrollBar::handle:horizontal {
            background: #22314c;
            min-width: 32px;
            border-radius: 5px;
        }

        QScrollBar::handle:horizontal:hover {
            background: #2f4770;
        }

        QScrollBar::add-line:horizontal,
        QScrollBar::sub-line:horizontal {
            width: 0px;
            border: none;
            background: transparent;
        }

        QScrollBar::add-page:horizontal,
        QScrollBar::sub-page:horizontal {
            background: transparent;
        }
    )");
}

void ChatWindow::setCurrentUser(const QJsonObject &user)
{
    QString username = user.value("username").toString("Unknown user");
    QString avatarUrl = user.value("avatarUrl").toString();

    currentUsername = username.trimmed().toLower();
    deviceId = "account:" + currentUsername;

    ui->usernameLabel->setText(username);
    ui->accountSubLabel->setText("RunSpace account");

    updateCurrentUserAvatar(avatarUrl);
    unlockAccountE2eeKey();
}

void ChatWindow::updateCurrentUserAvatar(const QString &avatarUrl)
{
    if (avatarUrl.isEmpty()) {
        return;
    }

    QString fullAvatarUrl = avatarUrl.startsWith("http")
        ? avatarUrl
        : "https://runspace.cloud" + avatarUrl;

    QNetworkRequest request{QUrl(fullAvatarUrl)};
    QNetworkReply *reply = networkManager->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        QByteArray data = reply->readAll();

        QPixmap pixmap;
        pixmap.loadFromData(data);

        if (!pixmap.isNull()) {
            QPixmap scaled = pixmap.scaled(
                44, 44,
                Qt::KeepAspectRatioByExpanding,
                Qt::SmoothTransformation
            );

            int x = (scaled.width() - 44) / 2;
            int y = (scaled.height() - 44) / 2;
            QPixmap cropped = scaled.copy(x, y, 44, 44);

            QPixmap rounded(44, 44);
            rounded.fill(Qt::transparent);

            QPainter painter(&rounded);
            painter.setRenderHint(QPainter::Antialiasing);

            QPainterPath path;
            path.addEllipse(0, 0, 44, 44);
            painter.setClipPath(path);
            painter.drawPixmap(0, 0, cropped);

            ui->avatarLabel->setFixedSize(44, 44);
            ui->avatarLabel->setPixmap(rounded);
            ui->avatarLabel->setScaledContents(false);
            ui->avatarLabel->setText("");
        }

        reply->deleteLater();
    });
}

void ChatWindow::addConversationItem(const QString &username, const QString &avatarUrl, bool verified, const QString &previewText)
{
    auto *item = new QListWidgetItem(ui->conversationList);
    item->setData(Qt::UserRole, username);
    item->setSizeHint(QSize(0, 72));

    auto *row = new QWidget(ui->conversationList);
    row->setObjectName("dmRow");
    row->setAttribute(Qt::WA_StyledBackground, true);

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(12);

    auto *avatarBubble = new QWidget(row);
    avatarBubble->setObjectName("avatarBubble");
    avatarBubble->setAttribute(Qt::WA_StyledBackground, true);
    avatarBubble->setFixedSize(44, 44);

    auto *avatarLayout = new QVBoxLayout(avatarBubble);
    avatarLayout->setContentsMargins(5, 5, 5, 5);

    auto *avatarImage = new QLabel(username.left(1).toUpper(), avatarBubble);
    avatarImage->setObjectName("avatarImage");
    avatarImage->setAlignment(Qt::AlignCenter);
    avatarImage->setFixedSize(34, 34);

    avatarLayout->addWidget(avatarImage, 0, Qt::AlignCenter);

    auto *textLayout = new QVBoxLayout();
    textLayout->setSpacing(2);

    auto *nameRow = new QHBoxLayout();
    nameRow->setContentsMargins(0, 0, 0, 0);
    nameRow->setSpacing(6);

    auto *nameLabel = new QLabel(username, row);
    nameLabel->setObjectName("dmName");

    nameRow->addWidget(nameLabel, 0, Qt::AlignVCenter);

    if (verified) {
        auto *verifiedLabel = new QLabel("✓", row);
        verifiedLabel->setStyleSheet("color: #58a6ff; font-size: 13px; font-weight: 700;");
        nameRow->addWidget(verifiedLabel, 0, Qt::AlignVCenter);
    }

    nameRow->addStretch();

    auto *preview = new QLabel(previewText.isEmpty() ? "No messages yet" : previewText, row);
    preview->setObjectName("dmPreview");

    textLayout->addLayout(nameRow);
    textLayout->addWidget(preview);

    layout->addWidget(avatarBubble, 0, Qt::AlignVCenter);
    layout->addLayout(textLayout);
    layout->addStretch();

    ui->conversationList->addItem(item);
    ui->conversationList->setItemWidget(item, row);

    if (!avatarUrl.isEmpty()) {
        QString fullAvatarUrl = avatarUrl.startsWith("http")
            ? avatarUrl
            : "https://runspace.cloud" + avatarUrl;

        QNetworkRequest request{QUrl(fullAvatarUrl)};
        QNetworkReply *reply = networkManager->get(request);

        connect(reply, &QNetworkReply::finished, this, [avatarImage, reply]() {
            QByteArray data = reply->readAll();

            QPixmap pixmap;
            pixmap.loadFromData(data);

            if (!pixmap.isNull()) {
                QPixmap scaled = pixmap.scaled(
                    34, 34,
                    Qt::KeepAspectRatioByExpanding,
                    Qt::SmoothTransformation
                );

                avatarImage->setPixmap(scaled);
                avatarImage->setScaledContents(false);
                avatarImage->setText("");
            }

            reply->deleteLater();
        });
    }
}


static QString rsBase64FromBio(BIO *bio)
{
    BUF_MEM *buffer = nullptr;
    BIO_get_mem_ptr(bio, &buffer);
    if (!buffer || !buffer->data || buffer->length <= 0) {
        return {};
    }
    return QByteArray(buffer->data, int(buffer->length)).toBase64();
}

bool ChatWindow::ensureLocalDeviceKeys()
{
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (configDir.isEmpty()) {
        configDir = QDir::homePath() + "/.config/runspace-qt-debian";
    }

    QDir dir(configDir);
    if (!dir.exists() && !dir.mkpath(".")) {
        qDebug() << "Could not create config dir:" << configDir;
        return false;
    }

    QString devicePath = dir.filePath("device-id.txt");
    QString privatePath = dir.filePath("private.pem");
    QString publicPath = dir.filePath("public.spki.b64");

    QFile deviceFile(devicePath);
    if (deviceFile.exists() && deviceFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        deviceId = QString::fromUtf8(deviceFile.readAll()).trimmed();
        deviceFile.close();
    }

    if (deviceId.isEmpty()) {
        deviceId = "qt-linux-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (deviceFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
            deviceFile.write(deviceId.toUtf8());
            deviceFile.close();
        }
    }

    QFile privFile(privatePath);
    QFile pubFile(publicPath);

    if (privFile.exists() && pubFile.exists()
        && privFile.open(QIODevice::ReadOnly | QIODevice::Text)
        && pubFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        privateKeyPem = QString::fromUtf8(privFile.readAll()).trimmed();
        publicKeyBase64 = QString::fromUtf8(pubFile.readAll()).trimmed();
        privFile.close();
        pubFile.close();
        return !deviceId.isEmpty() && !privateKeyPem.isEmpty() && !publicKeyBase64.isEmpty();
    }

    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr);
    if (!ctx) {
        qDebug() << "EVP_PKEY_CTX_new_id failed";
        return false;
    }

    EVP_PKEY *pkey = nullptr;
    if (EVP_PKEY_keygen_init(ctx) <= 0 ||
        EVP_PKEY_CTX_set_rsa_keygen_bits(ctx, 2048) <= 0 ||
        EVP_PKEY_keygen(ctx, &pkey) <= 0) {
        qDebug() << "RSA key generation failed";
        EVP_PKEY_CTX_free(ctx);
        return false;
    }

    EVP_PKEY_CTX_free(ctx);

    BIO *privBio = BIO_new(BIO_s_mem());
    BIO *pubBio = BIO_new(BIO_s_mem());

    if (!privBio || !pubBio ||
        !PEM_write_bio_PrivateKey(privBio, pkey, nullptr, nullptr, 0, nullptr, nullptr) ||
        !i2d_PUBKEY_bio(pubBio, pkey)) {
        qDebug() << "Key export failed";
        if (privBio) BIO_free(privBio);
        if (pubBio) BIO_free(pubBio);
        EVP_PKEY_free(pkey);
        return false;
    }

    BUF_MEM *privBuffer = nullptr;
    BIO_get_mem_ptr(privBio, &privBuffer);

    if (!privBuffer || !privBuffer->data || privBuffer->length <= 0) {
        qDebug() << "Private key buffer empty";
        BIO_free(privBio);
        BIO_free(pubBio);
        EVP_PKEY_free(pkey);
        return false;
    }

    privateKeyPem = QString::fromUtf8(QByteArray(privBuffer->data, int(privBuffer->length))).trimmed();
    publicKeyBase64 = rsBase64FromBio(pubBio).trimmed();

    BIO_free(privBio);
    BIO_free(pubBio);
    EVP_PKEY_free(pkey);

    if (privateKeyPem.isEmpty() || publicKeyBase64.isEmpty()) {
        return false;
    }

    if (privFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        privFile.write(privateKeyPem.toUtf8());
        privFile.close();
        privFile.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }

    if (pubFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        pubFile.write(publicKeyBase64.toUtf8());
        pubFile.close();
    }

    qDebug() << "Generated local E2EE device:" << deviceId;
    return true;
}

void ChatWindow::registerDeviceKey()
{
    // Legacy device-key registration is disabled.
    // Qt now uses account-level E2EE keys shared with the web client.
    unlockAccountE2eeKey();
}

void ChatWindow::unlockAccountE2eeKey()
{
    if (accountE2eeUnlocked || accountE2eeUnlockInProgress) {
        return;
    }

    if (currentUsername.trimmed().isEmpty() || currentUsername == "unknown user") {
        qDebug() << "Account E2EE unlock skipped: no current username";
        return;
    }

    accountE2eeUnlockInProgress = true;

    QNetworkRequest request{QUrl("https://runspace.cloud/api/e2ee/account-key")};
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkReply *reply = networkManager->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        QByteArray response = reply->readAll();
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        qDebug() << "Account E2EE key fetch status:" << status;
        qDebug() << "Account E2EE key fetch raw:" << response.left(200);

        if (reply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
            accountE2eeUnlockInProgress = false;
            qDebug() << "Account E2EE key fetch failed:" << reply->errorString();
            reply->deleteLater();
            return;
        }

        QJsonDocument doc = QJsonDocument::fromJson(response);
        if (!doc.isObject()) {
            qDebug() << "Account E2EE key response invalid JSON";
            accountE2eeUnlockInProgress = false;
            reply->deleteLater();
            return;
        }

        QJsonObject root = doc.object();
        if (!root.value("exists").toBool(false)) {
            QMessageBox::warning(
                this,
                "RunSpace Encryption",
                "This account has no encryption key yet. Open RunSpace Web once and create an encryption passphrase."
            );
            reply->deleteLater();
            return;
        }

        QInputDialog passDialog(this);
        passDialog.setWindowTitle("RunSpace Encryption");
        passDialog.setLabelText("Enter your RunSpace encryption passphrase:");
        passDialog.setTextEchoMode(QLineEdit::Password);
        passDialog.setStyleSheet(R"(
            QInputDialog {
                background: #0b1220;
                color: #e5eefc;
            }

            QLabel {
                color: #e5eefc;
                font-size: 13px;
            }

            QLineEdit {
                background: #111a2c;
                color: #ffffff;
                border: 1px solid #37517a;
                border-radius: 8px;
                padding: 8px;
                selection-background-color: #5865f2;
            }

            QPushButton {
                background: #111a2c;
                color: #e5eefc;
                border: 1px solid #263a59;
                border-radius: 8px;
                padding: 7px 14px;
            }

            QPushButton:hover {
                background: #17233a;
                border-color: #5865f2;
            }
        )");

        bool ok = passDialog.exec() == QDialog::Accepted;
        QString passphrase = passDialog.textValue();

        if (!ok || passphrase.size() < 8) {
            qDebug() << "Account E2EE unlock cancelled or passphrase too short";
            accountE2eeUnlockInProgress = false;
            reply->deleteLater();
            return;
        }

        QByteArray salt = QByteArray::fromBase64(root.value("salt").toString().toUtf8());
        QByteArray nonce = QByteArray::fromBase64(root.value("nonce").toString().toUtf8());
        QByteArray encryptedPrivate = QByteArray::fromBase64(root.value("encryptedPrivateKey").toString().toUtf8());
        int iterations = root.value("iterations").toInt(310000);

        QByteArray wrapKey = rsPbkdf2Sha256(passphrase, salt, iterations);
        if (wrapKey.size() != 32) {
            QMessageBox::warning(this, "RunSpace Encryption", "Could not derive encryption unlock key.");
            accountE2eeUnlockInProgress = false;
            reply->deleteLater();
            return;
        }

        bool decryptOk = false;
        QByteArray privateJwkJson = rsAesGcmDecryptBytes(encryptedPrivate, wrapKey, nonce, &decryptOk);

        if (!decryptOk || privateJwkJson.isEmpty()) {
            QMessageBox::warning(this, "RunSpace Encryption", "Wrong encryption passphrase or corrupted encrypted key.");
            accountE2eeUnlockInProgress = false;
            reply->deleteLater();
            return;
        }

        QString pem = rsPemPrivateKeyFromJwkJson(privateJwkJson);
        if (pem.trimmed().isEmpty()) {
            QMessageBox::warning(this, "RunSpace Encryption", "Could not import account private key.");
            accountE2eeUnlockInProgress = false;
            reply->deleteLater();
            return;
        }

        privateKeyPem = pem;
        publicKeyBase64 = root.value("publicKey").toString().trimmed();
        deviceId = "account:" + currentUsername;
        accountE2eeUnlocked = true;
        accountE2eeUnlockInProgress = false;

        qDebug() << "Account E2EE unlocked for:" << currentUsername;
        qDebug() << "Account E2EE deviceId:" << deviceId;
        qDebug() << "Account E2EE public key len:" << publicKeyBase64.size();
        qDebug() << "Account E2EE private pem len:" << privateKeyPem.size();

        if (!currentPeer.isEmpty()) {
            loadChatHistory(currentPeer);
        } else {
            loadConversations();
        }

        reply->deleteLater();
    });
}



void ChatWindow::handleNewConversation()
{
    NewConversationDialog dialog(this);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    QString username = dialog.username();

    if (username.isEmpty()) {
        return;
    }

    resetMessageArea();
    addMessageBubble("Searching user...", false);

    QString encodedUsername = QString::fromUtf8(QUrl::toPercentEncoding(username));
    QNetworkRequest request{QUrl("https://runspace.cloud/api/profile/public/" + encodedUsername)};

    QNetworkReply *reply = networkManager->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply, username]() {
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QByteArray body = reply->readAll();

        if (reply->error() != QNetworkReply::NoError || status == 404) {
            QMessageBox::warning(this, "RunSpace", "User not found");
            resetMessageArea();
            reply->deleteLater();
            return;
        }

        QJsonDocument doc = QJsonDocument::fromJson(body);
        QJsonObject obj = doc.object();

        QString finalUsername = obj.value("username").toString(username);
        QString avatarUrl = obj.value("avatarUrl").toString();
        bool verified = obj.value("status").toString() == "verified";

        if (finalUsername.isEmpty()) {
            finalUsername = username;
        }

        addConversationItem(finalUsername, avatarUrl, verified);

        ui->emptyConversationsLabel->hide();
        if (ui->chatHeaderLabel) {
            ui->chatHeaderLabel->show();
            ui->chatHeaderLabel->setText(finalUsername);
        }
        ui->messageView->hide();
        chatScrollArea->show();
        resetMessageArea();
        loadChatHistory(finalUsername);
    ui->messageEdit->show();
    ui->sendButton->show();

        reply->deleteLater();
    });
}


void ChatWindow::clearMainContentLayout()
{
    if (!ui || !ui->mainContentLayout) {
        return;
    }

    /*
     * This function is now only for temporary pages like Settings.
     * It must never delete chat widgets from the .ui file.
     */
    for (int i = ui->mainContentLayout->count() - 1; i >= 0; --i) {
        QLayoutItem *item = ui->mainContentLayout->itemAt(i);
        if (!item) {
            continue;
        }

        QWidget *w = item->widget();
        if (!w) {
            continue;
        }

        if (w->objectName() == "settingsPage") {
            qDebug() << "Removing settings page from main content";

            QLayoutItem *taken = ui->mainContentLayout->takeAt(i);

            w->hide();
            w->setParent(nullptr);

            delete taken;
            delete w;
        }
    }

    ui->mainContentLayout->invalidate();

    if (ui->mainContent) {
        ui->mainContent->updateGeometry();
        ui->mainContent->update();
    }
}


void ChatWindow::showChatInput(bool visible)
{
    ui->messageEdit->setVisible(visible);
    ui->sendButton->setVisible(visible);
}


void ChatWindow::showSettingsPage()
{
    currentPeer.clear();

    clearMainContentLayout();

    if (ui->chatHeaderLabel) {
        ui->chatHeaderLabel->hide();
    }

    if (ui->messageView) {
        ui->messageView->hide();
    }

    if (chatScrollArea) {
        chatScrollArea->hide();
    }

    showChatInput(false);

    QSettings settings("RunSpace", "RunSpaceQT");

    const QString theme = settings.value("appearance/theme", "dark").toString().toLower();
    const QString accentName = settings.value("appearance/accent", "blue").toString().toLower();
    const QString accent = rsAccentHex(accentName);

    const bool light = theme == "light";

    const QString bg = light ? "#f4f6fb" : "#0b101c";
    const QString panel = light ? "#ffffff" : "#101827";
    const QString card = light ? "#ffffff" : "#151d2e";
    const QString card2 = light ? "#f8fafc" : "#111827";
    const QString input = light ? "#ffffff" : "#0f1728";
    const QString text = light ? "#141824" : "#f4f6fb";
    const QString muted = light ? "#5d6b82" : "#aebbd0";
    const QString border = light ? "#c9d2e3" : "#2d3950";
    const QString hover = light ? "#eef2f8" : "#1d293d";

    auto *page = new QWidget(ui->mainContent);
    page->setObjectName("settingsPage");
    page->setAttribute(Qt::WA_StyledBackground, true);
    page->setStyleSheet(QString(
        "QWidget#settingsPage {"
        "background:%1;"
        "font-family:'Noto Sans','Inter','Segoe UI','Arial';"
        "}"
        "QWidget#settingsPage QLabel {"
        "color:%2;"
        "background:transparent;"
        "border:none;"
        "}"
        "QWidget#settingsPage QLineEdit {"
        "background:%3;"
        "color:%2;"
        "border:1px solid %4;"
        "border-radius:9px;"
        "padding:9px 12px;"
        "font-size:13px;"
        "}"
    ).arg(bg, text, input, border));

    auto *outer = new QVBoxLayout(page);
    outer->setContentsMargins(34, 28, 34, 28);
    outer->setSpacing(18);

    auto *header = new QWidget(page);
    header->setStyleSheet("background:transparent;border:none;");
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(12);

    auto *titleBox = new QWidget(header);
    titleBox->setStyleSheet("background:transparent;border:none;");
    auto *titleLayout = new QVBoxLayout(titleBox);
    titleLayout->setContentsMargins(0, 0, 0, 0);
    titleLayout->setSpacing(5);

    auto *title = new QLabel("Settings", titleBox);
    title->setStyleSheet(QString(
        "color:%1;"
        "font-size:28px;"
        "font-weight:800;"
        "letter-spacing:-0.6px;"
    ).arg(text));

    auto *subtitle = new QLabel("Control your RunSpace desktop experience.", titleBox);
    subtitle->setStyleSheet(QString(
        "color:%1;"
        "font-size:14px;"
        "font-weight:500;"
    ).arg(muted));

    titleLayout->addWidget(title);
    titleLayout->addWidget(subtitle);

    auto *beta = new QLabel("Linux beta", header);
    beta->setStyleSheet(QString(
        "background:%1;"
        "color:%2;"
        "border:1px solid %3;"
        "border-radius:999px;"
        "padding:6px 12px;"
        "font-size:12px;"
        "font-weight:700;"
    ).arg(panel, muted, border));

    headerLayout->addWidget(titleBox, 1);
    headerLayout->addWidget(beta, 0, Qt::AlignTop);

    outer->addWidget(header);

    auto buttonStyle = [=](bool active = false) {
        return QString(
            "QPushButton {"
            "background:%1;"
            "color:%2;"
            "border:1px solid %3;"
            "border-radius:9px;"
            "padding:9px 14px;"
            "font-size:13px;"
            "font-weight:700;"
            "}"
            "QPushButton:hover {"
            "background:%4;"
            "border-color:%5;"
            "}"
        ).arg(
            active ? accent : panel,
            active ? "#ffffff" : text,
            active ? accent : border,
            active ? accent : hover,
            accent
        );
    };

    auto *tabs = new QWidget(page);
    tabs->setStyleSheet("background:transparent;border:none;");
    auto *tabsLayout = new QHBoxLayout(tabs);
    tabsLayout->setContentsMargins(0, 0, 0, 0);
    tabsLayout->setSpacing(6);

    auto makeTab = [=](const QString &label) {
        auto *button = new QPushButton(label, tabs);
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::NoFocus);
        button->setMinimumHeight(38);
        button->setStyleSheet(buttonStyle(false));
        return button;
    };

    auto *accountTab = makeTab("Account");
    auto *privacyTab = makeTab("Privacy");
    auto *devicesTab = makeTab("Devices");
    auto *aboutTab = makeTab("About");

    tabsLayout->addWidget(accountTab);
    tabsLayout->addWidget(privacyTab);
    tabsLayout->addWidget(devicesTab);
    tabsLayout->addWidget(aboutTab);
    tabsLayout->addStretch();

    outer->addWidget(tabs);

    auto *contentHost = new QWidget(page);
    contentHost->setStyleSheet("background:transparent;border:none;");
    contentHost->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto *contentLayout = new QVBoxLayout(contentHost);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(14);

    outer->addWidget(contentHost, 1);

    auto clearContent = [=]() {
        while (contentLayout->count() > 0) {
            QLayoutItem *item = contentLayout->takeAt(0);
            if (QWidget *w = item->widget()) {
                w->hide();
                w->setParent(nullptr);
                w->deleteLater();
            }
            delete item;
        }
    };

    auto setActiveTab = [=](QPushButton *active) {
        accountTab->setStyleSheet(buttonStyle(active == accountTab));
        privacyTab->setStyleSheet(buttonStyle(active == privacyTab));
        devicesTab->setStyleSheet(buttonStyle(active == devicesTab));
        aboutTab->setStyleSheet(buttonStyle(active == aboutTab));
    };

    auto makeSectionTitle = [=](const QString &label) {
        auto *section = new QLabel(label, contentHost);
        section->setStyleSheet(QString(
            "color:%1;"
            "font-size:20px;"
            "font-weight:800;"
            "letter-spacing:-0.25px;"
            "margin-top:4px;"
        ).arg(text));
        return section;
    };

    auto makeCard = [=](QWidget *parent = nullptr) {
        auto *c = new QWidget(parent ? parent : contentHost);
        c->setObjectName("settingsCard");
        c->setAttribute(Qt::WA_StyledBackground, true);
        c->setStyleSheet(QString(
            "QWidget#settingsCard {"
            "background:%1;"
            "border:1px solid %2;"
            "border-radius:14px;"
            "}"
        ).arg(card, border));
        return c;
    };

    auto makeInfoLabel = [=](const QString &label, QWidget *parent, bool strong = false) {
        auto *l = new QLabel(label, parent);
        l->setWordWrap(true);
        l->setStyleSheet(QString(
            "color:%1;"
            "font-size:%2px;"
            "font-weight:%3;"
            "background:transparent;"
            "border:none;"
        ).arg(strong ? text : muted)
         .arg(strong ? 14 : 13)
         .arg(strong ? 800 : 500));
        return l;
    };

    auto makeSmallButton = [=](const QString &label, QWidget *parent) {
        auto *button = new QPushButton(label, parent);
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::NoFocus);
        button->setMinimumHeight(36);
        button->setStyleSheet(buttonStyle(false));
        return button;
    };

    auto showAccount = [=]() {
        setActiveTab(accountTab);
        clearContent();

        contentLayout->addWidget(makeSectionTitle("Account"));

        auto *profile = makeCard(contentHost);
        auto *profileLayout = new QHBoxLayout(profile);
        profileLayout->setContentsMargins(18, 18, 18, 18);
        profileLayout->setSpacing(18);

        auto *avatar = new QLabel("M", profile);
        avatar->setFixedSize(72, 72);
        avatar->setAlignment(Qt::AlignCenter);
        avatar->setStyleSheet(QString(
            "background:%1;"
            "color:#ffffff;"
            "border:1px solid %1;"
            "border-radius:36px;"
            "font-size:28px;"
            "font-weight:700;"
        ).arg(accent));

        auto *profileText = new QWidget(profile);
        profileText->setStyleSheet("background:transparent;border:none;");
        auto *profileTextLayout = new QVBoxLayout(profileText);
        profileTextLayout->setContentsMargins(0, 0, 0, 0);
        profileTextLayout->setSpacing(8);

        profileTextLayout->addWidget(makeInfoLabel("mxssy", profileText, true));
        profileTextLayout->addWidget(makeInfoLabel("RunSpace account", profileText));

        auto *profileInput = new QLineEdit("mxssy", profileText);
        profileInput->setMinimumHeight(40);

        profileTextLayout->addWidget(profileInput);

        profileLayout->addWidget(avatar, 0, Qt::AlignTop);
        profileLayout->addWidget(profileText, 1);

        contentLayout->addWidget(profile);

        auto *twoCol = new QWidget(contentHost);
        twoCol->setStyleSheet("background:transparent;border:none;");
        auto *twoColLayout = new QHBoxLayout(twoCol);
        twoColLayout->setContentsMargins(0, 0, 0, 0);
        twoColLayout->setSpacing(14);

        auto makePanel = [=](const QString &heading, const QString &body, const QString &buttonText) {
            auto *c = makeCard(twoCol);
            auto *l = new QVBoxLayout(c);
            l->setContentsMargins(16, 14, 16, 14);
            l->setSpacing(9);

            l->addWidget(makeInfoLabel(heading, c, true));
            l->addWidget(makeInfoLabel(body, c));
            l->addStretch();
            l->addWidget(makeSmallButton(buttonText, c));

            return c;
        };

        twoColLayout->addWidget(makePanel("Subscription", "Current plan: Free", "Manage"));
        twoColLayout->addWidget(makePanel("Security", "Two-factor authentication: Disabled", "Change password"));

        contentLayout->addWidget(twoCol);

        auto *logoutCard = makeCard(contentHost);
        auto *logoutLayout = new QVBoxLayout(logoutCard);
        logoutLayout->setContentsMargins(16, 14, 16, 14);
        logoutLayout->setSpacing(10);

        logoutLayout->addWidget(makeInfoLabel("Session", logoutCard, true));
        logoutLayout->addWidget(makeInfoLabel("Log out of this RunSpace desktop session and remove saved cookies on this device.", logoutCard));

        auto *logoutButton = new QPushButton("Log out", logoutCard);
        logoutButton->setObjectName("dangerLogoutButton");
        logoutButton->setCursor(Qt::PointingHandCursor);
        logoutButton->setFocusPolicy(Qt::NoFocus);
        logoutButton->setMinimumHeight(38);
        logoutButton->setStyleSheet(QString(
            "QPushButton#dangerLogoutButton {"
            "background:%1;"
            "color:#ffffff;"
            "border:1px solid #ef4444;"
            "border-radius:9px;"
            "padding:9px 14px;"
            "font-size:13px;"
            "font-weight:800;"
            "}"
            "QPushButton#dangerLogoutButton:hover {"
            "background:#dc2626;"
            "border-color:#f87171;"
            "}"
        ).arg(light ? "#ef4444" : "#991b1b"));

        connect(logoutButton, &QPushButton::clicked, this, &ChatWindow::handleLogout);

        logoutLayout->addWidget(logoutButton, 0, Qt::AlignLeft);
        contentLayout->addWidget(logoutCard);


        auto *history = makeCard(contentHost);
        auto *historyLayout = new QVBoxLayout(history);
        historyLayout->setContentsMargins(16, 14, 16, 14);
        historyLayout->setSpacing(9);

        historyLayout->addWidget(makeInfoLabel("Login history", history, true));

        auto *historyBox = new QLabel("Loading login history...", history);
        historyBox->setMinimumHeight(110);
        historyBox->setWordWrap(true);
        historyBox->setTextFormat(Qt::PlainText);
        historyBox->setStyleSheet(QString(
            "background:%1;"
            "color:%2;"
            "border:1px solid %3;"
            "border-radius:10px;"
            "padding:14px;"
            "font-size:13px;"
            "font-weight:600;"
        ).arg(card2, muted, border));

        historyLayout->addWidget(historyBox);

        QPointer<QLabel> historyGuard(historyBox);

        QNetworkRequest historyRequest(QUrl("https://runspace.cloud/api/account/login-history"));
        historyRequest.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        historyRequest.setRawHeader("X-RunSpace-Device-Id", deviceId.toUtf8());
        historyRequest.setRawHeader("X-RunSpace-Device-Name", "RunSpace QT Linux");

        QNetworkReply *historyReply = networkManager->get(historyRequest);

        QTimer::singleShot(15000, historyReply, [historyReply]() {
            if (historyReply && historyReply->isRunning()) {
                historyReply->abort();
            }
        });

        connect(historyReply, &QNetworkReply::finished, this, [=]() {
            QByteArray raw = historyReply->readAll();
            int status = historyReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

            if (!historyGuard) {
                historyReply->deleteLater();
                return;
            }

            if (historyReply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
                historyGuard->setText(
                    "Could not load login history.\n"
                    "API status: " + QString::number(status) + "\n" +
                    QString::fromUtf8(raw.left(500))
                );
                historyReply->deleteLater();
                return;
            }

            QJsonParseError parseError;
            QJsonDocument doc = QJsonDocument::fromJson(raw, &parseError);

            if (parseError.error != QJsonParseError::NoError) {
                historyGuard->setText(
                    "Could not parse login history response.\n" +
                    parseError.errorString()
                );
                historyReply->deleteLater();
                return;
            }

            QJsonArray entries;

            if (doc.isArray()) {
                entries = doc.array();
            } else {
                QJsonObject root = doc.object();

                if (root.value("loginHistory").isArray()) {
                    entries = root.value("loginHistory").toArray();
                } else if (root.value("history").isArray()) {
                    entries = root.value("history").toArray();
                } else if (root.value("items").isArray()) {
                    entries = root.value("items").toArray();
                } else if (root.value("logins").isArray()) {
                    entries = root.value("logins").toArray();
                } else if (root.value("loginEvents").isArray()) {
                    entries = root.value("loginEvents").toArray();
                } else if (root.value("sessions").isArray()) {
                    entries = root.value("sessions").toArray();
                } else if (root.value("entries").isArray()) {
                    entries = root.value("entries").toArray();
                } else if (root.value("data").isArray()) {
                    entries = root.value("data").toArray();
                }
            }

            auto getString = [](const QJsonObject &obj, const QStringList &keys) {
                for (const QString &key : keys) {
                    if (!obj.contains(key)) {
                        continue;
                    }

                    QJsonValue value = obj.value(key);

                    if (value.isString()) {
                        return value.toString();
                    }

                    if (value.isDouble()) {
                        return QString::number(value.toDouble(), 'f', 0);
                    }

                    if (value.isBool()) {
                        return value.toBool() ? QString("true") : QString("false");
                    }
                }

                return QString();
            };

            auto formatTime = [](const QString &rawTime) {
                if (rawTime.isEmpty()) {
                    return QString("Unknown time");
                }

                QDateTime dt = QDateTime::fromString(rawTime, Qt::ISODateWithMs);

                if (!dt.isValid()) {
                    dt = QDateTime::fromString(rawTime, Qt::ISODate);
                }

                if (!dt.isValid()) {
                    return rawTime;
                }

                return dt.toLocalTime().toString("yyyy-MM-dd HH:mm");
            };

            QStringList lines;

            if (entries.isEmpty()) {
                lines << "No login history returned by the server.";
            } else {
                int shown = 0;

                for (const QJsonValue &value : entries) {
                    if (!value.isObject()) {
                        continue;
                    }

                    QJsonObject item = value.toObject();

                    QString time = getString(item, {
                        "timestamp", "time", "createdAt", "loginAt",
                        "loggedInAt", "lastLoginAt", "date"
                    });

                    QString device = getString(item, {
                        "deviceName", "device", "client", "app", "userAgent"
                    });

                    QString ip = getString(item, {
                        "ip", "ipAddress", "ipPrefix", "remoteIp"
                    });

                    QString location = getString(item, {
                        "location", "country", "city"
                    });

                    QString statusText = getString(item, {
                        "status", "result", "success"
                    });

                    QString risk = getString(item, {
                        "riskScore", "risk", "score"
                    });

                    if (device.isEmpty()) {
                        device = "Unknown device";
                    }

                    QStringList meta;

                    if (!location.isEmpty()) {
                        meta << location;
                    }

                    if (!ip.isEmpty()) {
                        meta << ip;
                    }

                    if (!statusText.isEmpty()) {
                        meta << "Status: " + statusText;
                    }

                    if (!risk.isEmpty()) {
                        meta << "Risk: " + risk;
                    }

                    lines << "Login: " + formatTime(time);
                    lines << "Device: " + device;

                    if (!meta.isEmpty()) {
                        lines << meta.join(" · ");
                    }

                    lines << "";

                    shown++;

                    if (shown >= 5) {
                        break;
                    }
                }

                if (shown == 0) {
                    lines << "Login history response had no readable entries.";
                }
            }

            historyGuard->setText(lines.join("\n").trimmed());
            historyReply->deleteLater();
        });

        contentLayout->addWidget(history);

        auto *actions = new QWidget(contentHost);
        actions->setStyleSheet("background:transparent;border:none;");
        auto *actionsLayout = new QHBoxLayout(actions);
        actionsLayout->setContentsMargins(0, 0, 0, 0);
        actionsLayout->setSpacing(12);

        auto *communityButton = makeSmallButton("Community code", actions);
        auto *docsButton = makeSmallButton("Documentation", actions);
        auto *reportButton = makeSmallButton("Report issue", actions);

        connect(communityButton, &QPushButton::clicked, this, []() {
            QDesktopServices::openUrl(QUrl("https://runspace.cloud/community-rules/"));
        });

        connect(docsButton, &QPushButton::clicked, this, []() {
            QDesktopServices::openUrl(QUrl("https://runspace.cloud/api/"));
        });

        connect(reportButton, &QPushButton::clicked, this, []() {
            QDesktopServices::openUrl(QUrl("https://runspace.cloud/contact/"));
        });

        actionsLayout->addWidget(communityButton);
        actionsLayout->addWidget(docsButton);
        actionsLayout->addWidget(reportButton);

        contentLayout->addWidget(actions);
        contentLayout->addStretch();
    };
    auto showPrivacy = [=]() {
        setActiveTab(privacyTab);
        clearContent();

        contentLayout->addWidget(makeSectionTitle("Privacy"));

        auto makePrivacySwitch = [=](
            const QString &heading,
            const QString &body,
            const QString &settingsKey,
            bool defaultValue
        ) {
            QSettings privacySettings("RunSpace", "RunSpaceQT");
            const bool savedValue = privacySettings.value(settingsKey, defaultValue).toBool();

            auto *c = makeCard(contentHost);

            auto *row = new QHBoxLayout(c);
            row->setContentsMargins(16, 14, 14, 14);
            row->setSpacing(18);

            auto *textBox = new QWidget(c);
            textBox->setStyleSheet("background:transparent;border:none;");

            auto *textLayout = new QVBoxLayout(textBox);
            textLayout->setContentsMargins(0, 0, 0, 0);
            textLayout->setSpacing(5);

            textLayout->addWidget(makeInfoLabel(heading, textBox, true));
            textLayout->addWidget(makeInfoLabel(body, textBox));

            auto *toggle = new RsSwitchButton(c);
            toggle->setSwitchColors(
                accent,
                light ? "#e8edf6" : "#0f1728",
                border,
                "#ffffff"
            );

            toggle->blockSignals(true);
            toggle->setChecked(savedValue);
            toggle->setAnimatedPosition(savedValue ? 1.0 : 0.0);
            toggle->blockSignals(false);

            connect(toggle, &QPushButton::toggled, this, [=](bool enabled) {
                QSettings save("RunSpace", "RunSpaceQT");
                save.setValue(settingsKey, enabled);
                save.sync();
            });

            row->addWidget(textBox, 1);
            row->addWidget(toggle, 0, Qt::AlignVCenter);

            return c;
        };

        contentLayout->addWidget(makePrivacySwitch(
            "Require encrypted sending",
            "Block plain beta messages until full encrypted sending is available.",
            "privacy/endToEndEncryption",
            false
        ));

        contentLayout->addWidget(makePrivacySwitch(
            "Hide message previews",
            "Hide message text in the conversation list and show a generic preview instead.",
            "privacy/hideMessagePreviews",
            false
        ));

        contentLayout->addWidget(makePrivacySwitch(
            "Reduced metadata mode",
            "Prefer minimal client-side metadata for lightweight Linux sessions.",
            "privacy/reducedMetadataMode",
            true
        ));

        contentLayout->addWidget(makePrivacySwitch(
            "Device-key warnings",
            "Show warnings when device-key or encryption state looks unusual.",
            "privacy/deviceKeyWarnings",
            true
        ));

        contentLayout->addStretch();
    };

auto showDevices = [=]() {
        setActiveTab(devicesTab);
        clearContent();

        contentLayout->addWidget(makeSectionTitle("Devices"));

        auto *c = makeCard(contentHost);
        auto *l = new QVBoxLayout(c);
        l->setContentsMargins(16, 14, 16, 14);
        l->setSpacing(8);

        l->addWidget(makeInfoLabel("This device", c, true));
        l->addWidget(makeInfoLabel("RunSpace QT Linux lightweight beta", c));
        l->addWidget(makeInfoLabel("Device ID: " + deviceId, c));

        contentLayout->addWidget(c);
        contentLayout->addStretch();
    };

    auto showAbout = [=]() {
        setActiveTab(aboutTab);
        clearContent();

        contentLayout->addWidget(makeSectionTitle("About"));

        auto *c = makeCard(contentHost);
        auto *l = new QVBoxLayout(c);
        l->setContentsMargins(16, 14, 16, 14);
        l->setSpacing(8);

        l->addWidget(makeInfoLabel("RunSpace Lightweight Linux", c, true));
        l->addWidget(makeInfoLabel("A lightweight beta client for RunSpace direct messages on Linux.", c));
        l->addWidget(makeInfoLabel("Full desktop client features will arrive later.", c));

        contentLayout->addWidget(c);
        contentLayout->addStretch();
    };

    connect(accountTab, &QPushButton::clicked, this, showAccount);
    connect(privacyTab, &QPushButton::clicked, this, showPrivacy);
    connect(devicesTab, &QPushButton::clicked, this, showDevices);
    connect(aboutTab, &QPushButton::clicked, this, showAbout);

    showAccount();

    if (ui->mainContentLayout) {
        ui->mainContentLayout->addWidget(page);
    }
}





static QByteArray rsRandomBytes(int size)
{
    QByteArray out(size, 0);
    if (size <= 0) return {};
    if (RAND_bytes(reinterpret_cast<unsigned char*>(out.data()), size) != 1) {
        qDebug() << "E2EE random failed:" << ERR_error_string(ERR_get_error(), nullptr);
        return {};
    }
    return out;
}

static QByteArray rsAesGcmEncrypt(const QByteArray &plain, const QByteArray &key, const QByteArray &iv, bool *ok = nullptr)
{
    if (ok) *ok = false;

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return {};

    QByteArray cipher(plain.size(), 0);
    QByteArray tag(16, 0);
    int len = 0;
    int cipherLen = 0;

    bool success =
        EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1 &&
        EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, iv.size(), nullptr) == 1 &&
        EVP_EncryptInit_ex(
            ctx,
            nullptr,
            nullptr,
            reinterpret_cast<const unsigned char*>(key.constData()),
            reinterpret_cast<const unsigned char*>(iv.constData())
        ) == 1 &&
        EVP_EncryptUpdate(
            ctx,
            reinterpret_cast<unsigned char*>(cipher.data()),
            &len,
            reinterpret_cast<const unsigned char*>(plain.constData()),
            plain.size()
        ) == 1;

    if (success) {
        cipherLen = len;
        success =
            EVP_EncryptFinal_ex(
                ctx,
                reinterpret_cast<unsigned char*>(cipher.data()) + cipherLen,
                &len
            ) == 1;
        cipherLen += len;
    }

    if (success) {
        success = EVP_CIPHER_CTX_ctrl(
            ctx,
            EVP_CTRL_GCM_GET_TAG,
            tag.size(),
            reinterpret_cast<unsigned char*>(tag.data())
        ) == 1;
    }

    EVP_CIPHER_CTX_free(ctx);

    if (!success) {
        qDebug() << "E2EE AES-GCM encrypt failed:" << ERR_error_string(ERR_get_error(), nullptr);
        return {};
    }

    cipher.resize(cipherLen);
    if (ok) *ok = true;
    return cipher + tag;
}

static QByteArray rsRsaOaepEncryptSpkiBase64(const QString &publicKeyBase64, const QByteArray &data, bool *ok = nullptr)
{
    if (ok) *ok = false;

    QByteArray der = QByteArray::fromBase64(publicKeyBase64.trimmed().toUtf8());
    if (der.isEmpty()) {
        qDebug() << "E2EE RSA encrypt failed: empty public key DER";
        return {};
    }

    const unsigned char *ptr = reinterpret_cast<const unsigned char*>(der.constData());
    EVP_PKEY *pkey = d2i_PUBKEY(nullptr, &ptr, der.size());
    if (!pkey) {
        qDebug() << "E2EE RSA encrypt failed: d2i_PUBKEY:" << ERR_error_string(ERR_get_error(), nullptr);
        return {};
    }

    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(pkey, nullptr);
    if (!ctx) {
        EVP_PKEY_free(pkey);
        return {};
    }

    bool success =
        EVP_PKEY_encrypt_init(ctx) == 1 &&
        EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_OAEP_PADDING) == 1 &&
        EVP_PKEY_CTX_set_rsa_oaep_md(ctx, EVP_sha256()) == 1 &&
        EVP_PKEY_CTX_set_rsa_mgf1_md(ctx, EVP_sha256()) == 1;

    size_t outLen = 0;
    if (success) {
        success = EVP_PKEY_encrypt(
            ctx,
            nullptr,
            &outLen,
            reinterpret_cast<const unsigned char*>(data.constData()),
            data.size()
        ) == 1;
    }

    QByteArray out;
    if (success && outLen > 0) {
        out.resize(static_cast<int>(outLen));
        success = EVP_PKEY_encrypt(
            ctx,
            reinterpret_cast<unsigned char*>(out.data()),
            &outLen,
            reinterpret_cast<const unsigned char*>(data.constData()),
            data.size()
        ) == 1;
        out.resize(static_cast<int>(outLen));
    }

    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(pkey);

    if (!success) {
        qDebug() << "E2EE RSA-OAEP encrypt failed:" << ERR_error_string(ERR_get_error(), nullptr);
        return {};
    }

    if (ok) *ok = true;
    return out;
}


void ChatWindow::handleLogout()
{
    QMessageBox confirm(this);
    confirm.setWindowTitle("Log out");
    confirm.setIcon(QMessageBox::Question);
    confirm.setText("Log out of RunSpace on this device?");
    confirm.setInformativeText("This removes saved cookies and locks the encrypted account key on this desktop.");
    confirm.setStandardButtons(QMessageBox::Yes | QMessageBox::Cancel);
    confirm.setDefaultButton(QMessageBox::Cancel);

    confirm.setStyleSheet(R"(
        QMessageBox {
            background: #0b1220;
            color: #e5eefc;
        }

        QMessageBox QLabel {
            color: #e5eefc;
            font-size: 13px;
            background: transparent;
        }

        QMessageBox QPushButton {
            background: #111a2c;
            color: #e5eefc;
            border: 1px solid #263a59;
            border-radius: 8px;
            padding: 7px 14px;
            min-width: 72px;
            font-weight: 700;
        }

        QMessageBox QPushButton:hover {
            background: #17233a;
            border-color: #5865f2;
        }
    )");

    const QMessageBox::StandardButton answer =
        static_cast<QMessageBox::StandardButton>(confirm.exec());

    if (answer != QMessageBox::Yes) {
        return;
    }

    auto clearLocalSession = [this]() {
        QSettings authSettings("RunSpace", "RunSpaceQT");
        authSettings.remove("auth/cookies");
        authSettings.remove("auth/expiresAt");
        authSettings.setValue("auth/rememberMe", false);
        authSettings.sync();

        accountE2eeUnlocked = false;
        accountE2eeUnlockInProgress = false;
        privateKeyPem.clear();
        publicKeyBase64.clear();
        deviceId.clear();

        if (networkManager && networkManager->cookieJar()) {
            auto *jar = networkManager->cookieJar();
            const QList<QNetworkCookie> cookies = jar->cookiesForUrl(QUrl("https://runspace.cloud/"));
            for (const QNetworkCookie &cookie : cookies) {
                jar->deleteCookie(cookie);
            }
        }
    };

    if (!networkManager) {
        clearLocalSession();
        close();
        return;
    }

    QNetworkRequest request{QUrl("https://runspace.cloud/api/auth/logout")};
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkReply *reply = networkManager->post(request, QByteArray("{}"));

    connect(reply, &QNetworkReply::finished, this, [this, reply, clearLocalSession]() {
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        qDebug() << "Logout status:" << status;
        qDebug() << "Logout raw:" << reply->readAll();

        clearLocalSession();

        reply->deleteLater();
        close();
    });
}


void ChatWindow::handleSendMessage()
{
    QString message = ui->messageEdit->text().trimmed();

    if (message.isEmpty()) {
        return;
    }

    if (currentPeer.isEmpty()) {
        addMessageBubble("No conversation selected.", false);
        return;
    }

    QString pendingMessage = message;
    ui->messageEdit->clear();

    auto showSendError = [this, pendingMessage](const QString &text) {
        addMessageBubble(text, false);
        ui->messageEdit->setText(pendingMessage);
    };

    auto postBody = [this, pendingMessage](const QJsonObject &body) {
        QNetworkRequest request{QUrl("https://runspace.cloud/api/chat/send")};
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

        QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);

        qDebug() << "RunSpace outgoing message proof:";
        qDebug() << "  encrypted =" << body.value("encrypted").toInt(0);
        qDebug() << "  algorithm =" << body.value("algorithm").toString();
        qDebug() << "  payload =" << payload;

        QNetworkReply *reply = networkManager->post(request, payload);

        connect(reply, &QNetworkReply::finished, this, [this, reply, pendingMessage]() {
            QByteArray response = reply->readAll();
            int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

            qDebug() << "Send status:" << status;
            qDebug() << "Send raw:" << response;

            if (reply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
                QString errorText = "Message not sent.";

                QJsonDocument doc = QJsonDocument::fromJson(response);
                if (doc.isObject()) {
                    QString serverMessage = doc.object().value("message").toString();
                    if (!serverMessage.isEmpty()) {
                        errorText = serverMessage;
                    }
                }

                addMessageBubble(errorText, false);
                ui->messageEdit->setText(pendingMessage);
                reply->deleteLater();
                return;
            }

            addMessageBubble(pendingMessage, true);
            reply->deleteLater();
        });
    };

    QSettings privacySettings("RunSpace", "RunSpaceQT");
    const bool requireE2ee = privacySettings.value("privacy/endToEndEncryption", false).toBool();

    if (!requireE2ee) {
        QJsonObject body;
        body["to"] = currentPeer;
        body["text"] = pendingMessage;
        body["iv"] = "";
        body["encryptedKey"] = "";
        body["senderEncryptedKey"] = "";
        body["algorithm"] = "plain";
        body["encrypted"] = 0;
        body["recipientKeys"] = QJsonArray();
        body["senderKeys"] = QJsonArray();

        postBody(body);
        return;
    }

    if (!accountE2eeUnlocked || privateKeyPem.trimmed().isEmpty() || publicKeyBase64.trimmed().isEmpty()) {
        unlockAccountE2eeKey();
        showSendError("Encrypted message not sent: unlock this account's encryption key first.");
        return;
    }

    deviceId = "account:" + currentUsername;

    const QString encodedPeer = QString::fromUtf8(QUrl::toPercentEncoding(currentPeer));
    QNetworkRequest keyRequest{QUrl("https://runspace.cloud/api/e2ee/account-public-key/" + encodedPeer)};
    keyRequest.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkReply *keyReply = networkManager->get(keyRequest);

    connect(keyReply, &QNetworkReply::finished, this, [=]() {
        QByteArray response = keyReply->readAll();
        int status = keyReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        qDebug() << "E2EE key fetch status:" << status;
        qDebug() << "E2EE key fetch raw:" << response;

        if (keyReply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
            keyReply->deleteLater();
            showSendError("Encrypted message not sent: could not fetch recipient public keys.");
            return;
        }

        QJsonDocument keyDoc = QJsonDocument::fromJson(response);
        if (!keyDoc.isObject()) {
            keyReply->deleteLater();
            showSendError("Encrypted message not sent: invalid public-key response.");
            return;
        }

        QJsonObject keyRoot = keyDoc.object();
        QJsonArray keys;

        const bool peerHasAccountKey = keyRoot.value("exists").toBool(false);
        const QString peerPublicKey = keyRoot.value("publicKey").toString().trimmed();

        if (peerHasAccountKey && !peerPublicKey.isEmpty()) {
            QJsonObject accountKey;
            accountKey["deviceId"] = "account:" + currentPeer.trimmed().toLower();
            accountKey["publicKey"] = peerPublicKey;
            keys.append(accountKey);
        }

        if (keys.isEmpty()) {
            keyReply->deleteLater();
            showSendError("Encrypted message not sent: this user has not enabled encrypted messaging yet.");
            return;
        }

        QByteArray aesKey = rsRandomBytes(32);
        QByteArray iv = rsRandomBytes(12);

        if (aesKey.size() != 32 || iv.size() != 12) {
            keyReply->deleteLater();
            showSendError("Encrypted message not sent: secure random generation failed.");
            return;
        }

        bool aesOk = false;
        QByteArray cipherAndTag = rsAesGcmEncrypt(pendingMessage.toUtf8(), aesKey, iv, &aesOk);

        if (!aesOk || cipherAndTag.isEmpty()) {
            keyReply->deleteLater();
            showSendError("Encrypted message not sent: AES-GCM encryption failed.");
            return;
        }

        QJsonArray recipientKeys;

        for (const QJsonValue &value : keys) {
            if (!value.isObject()) continue;

            QJsonObject k = value.toObject();
            QString peerDeviceId = k.value("deviceId").toString().trimmed();
            QString peerPublicKey = k.value("publicKey").toString().trimmed();

            if (peerDeviceId.isEmpty() || peerPublicKey.isEmpty()) {
                continue;
            }

            bool rsaOk = false;
            QByteArray encryptedAes = rsRsaOaepEncryptSpkiBase64(peerPublicKey, aesKey, &rsaOk);

            if (!rsaOk || encryptedAes.isEmpty()) {
                qDebug() << "E2EE skipped bad peer key:" << peerDeviceId;
                continue;
            }

            QJsonObject item;
            item["deviceId"] = peerDeviceId;
            item["encryptedKey"] = QString::fromLatin1(encryptedAes.toBase64());
            recipientKeys.append(item);
        }

        if (recipientKeys.isEmpty()) {
            keyReply->deleteLater();
            showSendError("Encrypted message not sent: could not encrypt the message key for the recipient account.");
            return;
        }

        bool selfRsaOk = false;
        QByteArray encryptedSelfAes = rsRsaOaepEncryptSpkiBase64(publicKeyBase64, aesKey, &selfRsaOk);

        if (!selfRsaOk || encryptedSelfAes.isEmpty()) {
            keyReply->deleteLater();
            showSendError("Encrypted message not sent: could not encrypt the message key for this device.");
            return;
        }

        QJsonArray senderKeys;
        QJsonObject selfKey;
        selfKey["deviceId"] = deviceId;
        selfKey["encryptedKey"] = QString::fromLatin1(encryptedSelfAes.toBase64());
        senderKeys.append(selfKey);

        QJsonObject body;
        body["to"] = currentPeer;
        body["text"] = QString::fromLatin1(cipherAndTag.toBase64());
        body["iv"] = QString::fromLatin1(iv.toBase64());
        body["encryptedKey"] = "";
        body["senderEncryptedKey"] = "";
        body["algorithm"] = "AES-GCM";
        body["encrypted"] = 1;
        body["recipientKeys"] = recipientKeys;
        body["senderKeys"] = senderKeys;

        qDebug() << "E2EE recipient key count:" << recipientKeys.size();
        qDebug() << "E2EE sender key count:" << senderKeys.size();

        keyReply->deleteLater();
        postBody(body);
    });
}



void ChatWindow::handleConversationSelected()
{
    // Leave Settings mode completely before opening a chat.
    clearMainContentLayout();

    if (!chatScrollArea) {
        setupChatBubbleArea();
    }

    if (ui->chatHeaderLabel) {
        ui->chatHeaderLabel->show();
    }

    if (ui->messageView) {
        ui->messageView->hide();
    }

    if (chatScrollArea) {
        chatScrollArea->show();
        chatScrollArea->raise();
    }

    showChatInput(true);

    auto *item = ui->conversationList->currentItem();
    if (!item) {
        qDebug() << "No current item";
        return;
    }

    QString username = item->data(Qt::UserRole).toString();
    qDebug() << "Selected username:" << username;

    if (username.isEmpty()) {
        qDebug() << "Selected username empty";
        return;
    }

    currentPeer = username;
    qDebug() << "Loading history for:" << username;

    ui->chatHeaderLabel->setText(username);
    ui->messageView->hide();

    if (chatScrollArea) {
        chatScrollArea->show();
    }

    resetMessageArea();
    loadChatHistory(username);

    ui->messageEdit->show();
    ui->sendButton->show();
}



void ChatWindow::setupChatBubbleArea()
{
    chatScrollArea = new QScrollArea(ui->mainContent);
    chatScrollArea->setWidgetResizable(true);
    chatScrollArea->setFrameShape(QFrame::NoFrame);
    chatScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    chatScrollArea->setStyleSheet("QScrollArea { background: #0b1220; border: none; }");

    chatMessagesWidget = new QWidget(chatScrollArea);
    chatMessagesWidget->setStyleSheet("background: #0b1220;");

    chatMessagesLayout = new QVBoxLayout(chatMessagesWidget);
    chatMessagesLayout->setContentsMargins(22, 16, 22, 16);
    chatMessagesLayout->setSpacing(10);
    chatMessagesLayout->addStretch();

    chatScrollArea->setWidget(chatMessagesWidget);

    int index = ui->mainContentLayout->indexOf(ui->messageView);

    ui->messageView->hide();
    ui->messageView->setMaximumHeight(0);
    ui->messageView->setMinimumHeight(0);

    ui->mainContentLayout->insertWidget(index, chatScrollArea, 1);
    chatScrollArea->setMinimumHeight(300);
    chatScrollArea->hide();
}

void ChatWindow::resetMessageArea()
{
    if (!chatMessagesLayout) {
        return;
    }

    while (chatMessagesLayout->count() > 0) {
        QLayoutItem *item = chatMessagesLayout->takeAt(0);

        if (item->widget()) {
            item->widget()->deleteLater();
        }

        delete item;
    }

    chatMessagesLayout->addStretch();
}

void ChatWindow::addMessageBubble(const QString &message, bool ownMessage)
{
    if (!chatMessagesLayout) {
        return;
    }

    QString text = message.toHtmlEscaped();

    if (chatMessagesLayout->count() > 0) {
        QLayoutItem *last = chatMessagesLayout->itemAt(chatMessagesLayout->count() - 1);
        if (last && last->spacerItem()) {
            chatMessagesLayout->removeItem(last);
            delete last;
        }
    }

    const int viewportWidth = chatScrollArea && chatScrollArea->viewport()
        ? chatScrollArea->viewport()->width()
        : 900;

    auto *row = new QWidget(chatMessagesWidget);
    auto *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(24, 0, 24, 0);
    rowLayout->setSpacing(0);

    auto *bubble = new QLabel(text, row);
    bubble->setWordWrap(true);
    bubble->setTextInteractionFlags(Qt::TextSelectableByMouse);
    bubble->setContentsMargins(12, 9, 12, 9);

    const int maxBubbleWidth = qBound(280, int(viewportWidth * 0.48), 620);

    QFontMetrics metrics(bubble->font());
    int longestLineWidth = 0;

    for (const QString &line : message.split('\n')) {
        longestLineWidth = qMax(longestLineWidth, metrics.horizontalAdvance(line));
    }

    const int desiredWidth = qBound(56, longestLineWidth + 36, maxBubbleWidth);
    bubble->setFixedWidth(desiredWidth);
    bubble->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);

    if (ownMessage) {
        bubble->setStyleSheet(
            "QLabel {"
            "background: #145c99;"
            "color: #ffffff;"
            "border-radius: 14px;"
            "font-size: 14px;"
            "line-height: 135%;"
            "}"
        );

        rowLayout->addStretch();
        rowLayout->addWidget(bubble, 0, Qt::AlignRight);
    } else {
        bubble->setStyleSheet(
            "QLabel {"
            "background: #111a2c;"
            "color: #d7e3f5;"
            "border: 1px solid #22314c;"
            "border-radius: 14px;"
            "font-size: 14px;"
            "line-height: 135%;"
            "}"
        );

        rowLayout->addWidget(bubble, 0, Qt::AlignLeft);
        rowLayout->addStretch();
    }

    chatMessagesLayout->addWidget(row);
    chatMessagesLayout->addStretch();

    QTimer::singleShot(0, this, [this]() {
        if (chatScrollArea) {
            chatScrollArea->verticalScrollBar()->setValue(
                chatScrollArea->verticalScrollBar()->maximum()
            );
        }
    });
}



void ChatWindow::loadConversations()
{
    QNetworkRequest request{QUrl("https://runspace.cloud/api/chat/conversations")};
    QNetworkReply *reply = networkManager->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        QByteArray body = reply->readAll();
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        qDebug() << "Conversations status:" << status;
        qDebug() << "Conversations raw:" << body;

        if (reply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
            reply->deleteLater();
            return;
        }

        QJsonDocument doc = QJsonDocument::fromJson(body);
        if (!doc.isArray()) {
            reply->deleteLater();
            return;
        }

        ui->conversationList->clear();

        QJsonArray rows = doc.array();

        if (rows.isEmpty()) {
            ui->emptyConversationsLabel->show();
            reply->deleteLater();
            return;
        }

        ui->emptyConversationsLabel->hide();

        ui->conversationList->clearSelection();
        currentPeer.clear();
        if (ui->chatHeaderLabel) {
        ui->chatHeaderLabel->setText("Your messages");

    ui->conversationList->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->conversationList->setMinimumHeight(0);
    ui->conversationList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    ui->conversationList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->conversationList->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    if (ui->accountBox) {
        ui->accountBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }

    }
        resetMessageArea();

        if (chatScrollArea) {
            chatScrollArea->hide();
        }

        ui->messageEdit->hide();
        ui->sendButton->hide();

        for (const QJsonValue &value : rows) {
            QJsonObject obj = value.toObject();

            QString peer = obj.value("peer").toString();
            if (peer.isEmpty()) {
                peer = obj.value("username").toString();
            }

            if (peer.isEmpty()) {
                continue;
            }

            bool verified = obj.value("status").toString() == "verified";

            QString preview = obj.value("text").toString();
            if (preview.isEmpty()) {
                preview = obj.value("message").toString();
            }

            if (obj.value("encrypted").toBool(false)) {
                QString plainPreview = decryptMessageObject(obj);
                preview = plainPreview.isEmpty() ? "Encrypted message" : plainPreview;
            }

            preview = preview.simplified();

            if (preview.length() > 32) {
                preview = preview.left(32) + "...";
            }

            addConversationItem(peer, "", verified, preview);
        }

        reply->deleteLater();
    });
}




static QString rsOpenSslError()
{
    unsigned long err = ERR_get_error();
    if (err == 0) {
        return "no OpenSSL error";
    }

    char buf[256];
    ERR_error_string_n(err, buf, sizeof(buf));
    return QString::fromUtf8(buf);
}

QString ChatWindow::decryptMessageObject(const QJsonObject &obj)
{
    deviceId = "account:" + currentUsername;

    qDebug() << "Decrypt: current account deviceId:" << deviceId;

    if (!accountE2eeUnlocked || privateKeyPem.trimmed().isEmpty()) {
        qDebug() << "Decrypt skipped: account E2EE key is not unlocked yet";
        if (!accountE2eeUnlockInProgress) {
            unlockAccountE2eeKey();
        }
        return {};
    }

    QString cipherB64 = obj.value("text").toString();
    if (cipherB64.isEmpty()) cipherB64 = obj.value("message").toString();

    QString ivB64 = obj.value("iv").toString();
    QString algorithm = obj.value("algorithm").toString();

    if (cipherB64.isEmpty() || ivB64.isEmpty() ||
        algorithm.compare("AES-GCM", Qt::CaseInsensitive) != 0) {
        qDebug() << "Decrypt failed: missing cipher/iv or bad algorithm"
                 << "cipherEmpty" << cipherB64.isEmpty()
                 << "ivEmpty" << ivB64.isEmpty()
                 << "algorithm" << algorithm;
        return {};
    }

    QJsonArray allKeys;

    QJsonArray senderKeys = obj.value("senderKeys").toArray();
    QJsonArray recipientKeys = obj.value("recipientKeys").toArray();

    for (const QJsonValue &v : senderKeys) allKeys.append(v);
    for (const QJsonValue &v : recipientKeys) allKeys.append(v);

    QString encryptedAesB64;
    for (const QJsonValue &v : allKeys) {
        QJsonObject k = v.toObject();
        QString keyDeviceId = k.value("deviceId").toString();
        qDebug() << "Decrypt key candidate:" << keyDeviceId;

        if (keyDeviceId.trimmed() == deviceId.trimmed()) {
            encryptedAesB64 = k.value("encryptedKey").toString();
            break;
        }
    }

    qDebug() << "Decrypt: allKeys count:" << allKeys.size();
    qDebug() << "Decrypt: found key for device:" << !encryptedAesB64.isEmpty();

    if (encryptedAesB64.isEmpty()) {
        qDebug() << "Decrypt failed: no encrypted AES key for deviceId:" << deviceId;
        return {};
    }

    QByteArray encryptedAes = QByteArray::fromBase64(encryptedAesB64.toUtf8());
    QByteArray cipherAndTag = QByteArray::fromBase64(cipherB64.toUtf8());
    QByteArray iv = QByteArray::fromBase64(ivB64.toUtf8());

    if (encryptedAes.isEmpty() || cipherAndTag.size() <= 16 || iv.isEmpty()) {
        return {};
    }

    QByteArray privatePemBytes = privateKeyPem.toUtf8();
    qDebug() << "Decrypt private key bytes:" << privatePemBytes.size();
    qDebug() << "Decrypt private key starts:" << privateKeyPem.left(27);
    qDebug() << "Decrypt private key ends:" << privateKeyPem.right(25);

    BIO *bio = BIO_new_mem_buf(static_cast<const void*>(privatePemBytes.constData()), privatePemBytes.size());
    if (!bio) {
        qDebug() << "Decrypt failed: BIO_new_mem_buf failed";
        return {};
    }

    EVP_PKEY *pkey = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
    BIO_free(bio);

    qDebug() << "Decrypt private key loaded:" << (pkey != nullptr);

    if (!pkey) {
        qDebug() << "Decrypt failed: could not read private key";
        return {};
    }

    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(pkey, nullptr);
    if (!ctx) {
        EVP_PKEY_free(pkey);
        return {};
    }

    QByteArray rawAes;
    size_t outLen = 0;

    if (EVP_PKEY_decrypt_init(ctx) <= 0 ||
        EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_OAEP_PADDING) <= 0 ||
        EVP_PKEY_CTX_set_rsa_oaep_md(ctx, EVP_sha256()) <= 0 ||
        EVP_PKEY_CTX_set_rsa_mgf1_md(ctx, EVP_sha256()) <= 0 ||
        EVP_PKEY_decrypt(ctx, nullptr, &outLen,
                         reinterpret_cast<const unsigned char*>(encryptedAes.constData()),
                         encryptedAes.size()) <= 0) {
        qDebug() << "Decrypt failed: RSA-OAEP preflight failed:" << rsOpenSslError();
        EVP_PKEY_CTX_free(ctx);
        EVP_PKEY_free(pkey);
        return {};
    }

    rawAes.resize(int(outLen));
    if (EVP_PKEY_decrypt(ctx,
                         reinterpret_cast<unsigned char*>(rawAes.data()),
                         &outLen,
                         reinterpret_cast<const unsigned char*>(encryptedAes.constData()),
                         encryptedAes.size()) <= 0) {
        EVP_PKEY_CTX_free(ctx);
        EVP_PKEY_free(pkey);
        return {};
    }

    rawAes.resize(int(outLen));
    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(pkey);

    QByteArray ciphertext = cipherAndTag.left(cipherAndTag.size() - 16);
    QByteArray tag = cipherAndTag.right(16);

    EVP_CIPHER_CTX *aesCtx = EVP_CIPHER_CTX_new();
    if (!aesCtx) return {};

    QByteArray plaintext;
    plaintext.resize(ciphertext.size() + 16);

    int len = 0;
    int plaintextLen = 0;

    bool ok =
        EVP_DecryptInit_ex(aesCtx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1 &&
        EVP_CIPHER_CTX_ctrl(aesCtx, EVP_CTRL_GCM_SET_IVLEN, iv.size(), nullptr) == 1 &&
        EVP_DecryptInit_ex(aesCtx, nullptr, nullptr,
                           reinterpret_cast<const unsigned char*>(rawAes.constData()),
                           reinterpret_cast<const unsigned char*>(iv.constData())) == 1 &&
        EVP_DecryptUpdate(aesCtx,
                          reinterpret_cast<unsigned char*>(plaintext.data()),
                          &len,
                          reinterpret_cast<const unsigned char*>(ciphertext.constData()),
                          ciphertext.size()) == 1;

    if (ok) {
        plaintextLen = len;
        ok = EVP_CIPHER_CTX_ctrl(aesCtx, EVP_CTRL_GCM_SET_TAG, tag.size(),
                                 const_cast<char*>(tag.constData())) == 1 &&
             EVP_DecryptFinal_ex(aesCtx,
                                  reinterpret_cast<unsigned char*>(plaintext.data()) + plaintextLen,
                                  &len) == 1;
        plaintextLen += len;
    }

    EVP_CIPHER_CTX_free(aesCtx);

    if (!ok) {
        qDebug() << "Decrypt failed: AES-GCM decrypt failed for device:" << deviceId
                 << "cipherSize" << ciphertext.size()
                 << "ivSize" << iv.size()
                 << "tagSize" << tag.size()
                 << "aesSize" << rawAes.size();
        return {};
    }

    plaintext.resize(plaintextLen);
    return QString::fromUtf8(plaintext);
}


void ChatWindow::loadChatHistory(const QString &peer)
{
    QString encodedPeer = QString::fromUtf8(QUrl::toPercentEncoding(peer));
    QString historyUrl = "https://runspace.cloud/api/chat/history/" + encodedPeer;

    qDebug() << "Loading history URL:" << historyUrl;

    QNetworkRequest request{QUrl(historyUrl)};
    QNetworkReply *reply = networkManager->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        QByteArray body = reply->readAll();
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        qDebug() << "History status:" << status;
        qDebug() << "History raw:" << body;

        resetMessageArea();

        if (reply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
            addMessageBubble("Could not load message history.", false);
            reply->deleteLater();
            return;
        }

        QJsonDocument doc = QJsonDocument::fromJson(body);

        if (!doc.isArray()) {
            addMessageBubble("No messages yet.", false);
            reply->deleteLater();
            return;
        }

        QJsonArray rows = doc.array();

        if (rows.isEmpty()) {
            addMessageBubble("No messages yet.", false);
            reply->deleteLater();
            return;
        }

        QString me = ui->usernameLabel->text().trimmed();

        for (const QJsonValue &value : rows) {
            QJsonObject obj = value.toObject();

            QString msg = obj.value("text").toString();
            if (msg.isEmpty()) msg = obj.value("message").toString();
            if (msg.isEmpty()) msg = obj.value("Message").toString();
            if (msg.isEmpty()) msg = obj.value("m").toString();

            QString from = obj.value("from").toString();
            if (from.isEmpty()) from = obj.value("fromUser").toString();
            if (from.isEmpty()) from = obj.value("FromUser").toString();
            if (from.isEmpty()) from = obj.value("f").toString();

            bool own = !from.isEmpty() && from.compare(me, Qt::CaseInsensitive) == 0;

            bool encrypted = obj.value("encrypted").toBool(false);

            if (encrypted) {
                QString plain = decryptMessageObject(obj);
                addMessageBubble(plain.isEmpty() ? "Encrypted message" : plain, own);
            } else if (!msg.isEmpty()) {
                addMessageBubble(msg, own);
            }
        }

        reply->deleteLater();
    });
}



ChatWindow::~ChatWindow()
{
    delete ui;
}
