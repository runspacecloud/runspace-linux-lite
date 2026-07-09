#ifndef APICLIENT_H
#define APICLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkCookieJar>
#include <QJsonObject>

class ApiClient : public QObject
{
    Q_OBJECT

public:
    explicit ApiClient(QObject *parent = nullptr);

    void login(const QString &username, const QString &password, bool rememberMe = false);
    void loginWithKeyFile(const QString &username, const QString &keyContent, const QString &totpCode = QString());
    void registerUser(const QString &username, const QString &email, const QString &password);
    void getProfile();
    void getMe();
    QNetworkAccessManager *networkAccessManager() const;

signals:
    void loginSuccess(QJsonObject data);
    void registerSuccess(QJsonObject data);
    void loginFailed(QString error);
    void registerFailed(QString error);
    void profileLoaded(QJsonObject data);
    void meLoaded(QJsonObject data);
    void requestFailed(QString error);

private:
    QNetworkAccessManager *manager;
    QString baseUrl = "https://runspace.cloud/api";

    void postJson(const QString &endpoint, const QJsonObject &body);
    void getJson(const QString &endpoint);
};

#endif
