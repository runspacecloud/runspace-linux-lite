#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QJsonObject>
#include <QPushButton>
#include <QTimer>
#include "apiclient.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void showWelcomePage();
    void showPasswordLoginPage();
    void showKeyLoginPage();
    void showRegisterPage();

    void handleLogin();
    void handleRegister();
    void handleChooseKeyFile();
    void handleLoginWithKey();

    void onLoginSuccess(QJsonObject data);
    void onLoginFailed(QString error);
    void onRegisterSuccess(QJsonObject data);
    void onRegisterFailed(QString error);
    void onRequestFailed(QString error);
    void onMeLoaded(QJsonObject data);

private:
    Ui::MainWindow *ui;
    ApiClient *apiClient;

    QString selectedKeyFilePath;
    QString selectedKeyContent;

    void setLoading(QPushButton *button, const QString &text);
    void clearLoading();
    QPushButton *loadingButton = nullptr;
    QString loadingButtonOriginalText;
    QTimer *loadingTimer = nullptr;
    int loadingFrame = 0;
    void updateLoadingSpinner();
};

#endif
