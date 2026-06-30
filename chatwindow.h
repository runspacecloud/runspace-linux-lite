#ifndef CHATWINDOW_H
#define CHATWINDOW_H

#include <QMainWindow>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QWidget>
#include <QNetworkAccessManager>
#include <QJsonObject>

namespace Ui {
class ChatWindow;
}

class ChatWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ChatWindow(QNetworkAccessManager *sharedManager = nullptr, QWidget *parent = nullptr);
    ~ChatWindow();

    void setCurrentUser(const QJsonObject &user);
    void registerDeviceKey();

private slots:
    void handleNewConversation();
    void handleConversationSelected();
    void handleSendMessage();
    void showSettingsPage();
    void handleLogout();

private:
    void setupChatBubbleArea();
    void addMessageBubble(const QString &message, bool ownMessage);
    void resetMessageArea();
    void loadChatHistory(const QString &peer);
    void loadConversations();
    void clearMainContentLayout();
    void showChatInput(bool visible);
    Ui::ChatWindow *ui;
    QNetworkAccessManager *networkManager;
    QScrollArea *chatScrollArea = nullptr;
    QWidget *chatMessagesWidget = nullptr;
    QVBoxLayout *chatMessagesLayout = nullptr;
    QString currentPeer;
    QString currentUsername;
    QString deviceId;
    QString publicKeyBase64;
    QString privateKeyPem;
    bool accountE2eeUnlocked = false;
    bool accountE2eeUnlockInProgress = false;
    bool ensureLocalDeviceKeys();
    void unlockAccountE2eeKey();
    QString decryptMessageObject(const QJsonObject &obj);
    void addConversationItem(const QString &username, const QString &avatarUrl, bool verified, const QString &previewText = "No messages yet");
    void updateCurrentUserAvatar(const QString &avatarUrl);
};

#endif
