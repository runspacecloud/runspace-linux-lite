#include "chatwindow.h"
#include "ui_chatwindow.h"
#include "newconversationdialog.h"

#include <QAbstractItemView>
#include <QDebug>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QScrollBar>
#include <QSizePolicy>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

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
