#include "apiclient.h"

#include <QNetworkRequest>
#include <QJsonDocument>
#include <QUrl>

ApiClient::ApiClient(QObject *parent)
    : QObject(parent),
      manager(new QNetworkAccessManager(this))
{
    manager->setCookieJar(new QNetworkCookieJar(manager));
}

void ApiClient::login(const QString &username, const QString &password, bool rememberMe)
{
    QJsonObject body;
    body["username"] = username;
    body["password"] = password;
    body["rememberMe"] = rememberMe;
    body["rememberDays"] = rememberMe ? 30 : 0;

    postJson("/auth/login", body);
}

void ApiClient::loginWithKeyFile(const QString &username, const QString &keyContent, const QString &totpCode)
{
    Q_UNUSED(username);

    QJsonObject body;
    body["accountKey"] = keyContent.trimmed();

    if (!totpCode.trimmed().isEmpty()) {
        body["totpCode"] = totpCode.trimmed();
    }

    postJson("/auth/unlock", body);
}

void ApiClient::registerUser(const QString &username, const QString &email, const QString &password)
{
    QJsonObject body;
    body["username"] = username;
    body["email"] = email;
    body["password"] = password;

    postJson("/auth/register", body);
}

void ApiClient::getProfile()
{
    getJson("/profile");
}

void ApiClient::getMe()
{
    getJson("/me");
}

void ApiClient::postJson(const QString &endpoint, const QJsonObject &body)
{
    QNetworkRequest request(QUrl(baseUrl + endpoint));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkReply *reply = manager->post(request, QJsonDocument(body).toJson());

    connect(reply, &QNetworkReply::finished, this, [this, reply, endpoint]() {
        QByteArray response = reply->readAll();
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        qDebug() << "POST endpoint:" << endpoint;
        qDebug() << "POST status:" << status;
        qDebug() << "POST raw:" << response;

        QJsonDocument json = QJsonDocument::fromJson(response);
        QJsonObject obj = json.object();

        if (reply->error() == QNetworkReply::NoError && status >= 200 && status < 300) {
            if (endpoint == "/auth/login" || endpoint == "/auth/unlock") {
                emit loginSuccess(obj);
            } else if (endpoint == "/auth/register") {
                emit registerSuccess(obj);
            }
        } else {
            QString error = obj.value("message").toString();
            if (error.isEmpty()) {
                error = reply->errorString();
            }

            if (endpoint == "/auth/login" || endpoint == "/auth/unlock") {
                emit loginFailed(error);
            } else if (endpoint == "/auth/register") {
                emit registerFailed(error);
            } else {
                emit requestFailed(error);
            }
        }

        reply->deleteLater();
    });
}

void ApiClient::getJson(const QString &endpoint)
{
    QNetworkRequest request(QUrl(baseUrl + endpoint));

    QNetworkReply *reply = manager->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply, endpoint]() {
        QByteArray response = reply->readAll();
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        QJsonDocument json = QJsonDocument::fromJson(response);
        QJsonObject obj = json.object();

        if (reply->error() == QNetworkReply::NoError && status >= 200 && status < 300) {
            if (endpoint == "/profile") {
                emit profileLoaded(obj);
            } else if (endpoint == "/me") {
                emit meLoaded(obj);
            }
        } else {
            QString error = obj.value("message").toString();
            if (error.isEmpty()) {
                error = reply->errorString();
            }

            emit requestFailed(error);
        }

        reply->deleteLater();
    });
}


QNetworkAccessManager *ApiClient::networkAccessManager() const
{
    return manager;
}
