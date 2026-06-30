#include "chatwindow.h"
#include "ui_chatwindow.h"

#include <QByteArray>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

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
