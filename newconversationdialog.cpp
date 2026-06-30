#include "newconversationdialog.h"

#include <QVBoxLayout>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QHBoxLayout>

NewConversationDialog::NewConversationDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("New Conversation");
    setFixedSize(380, 190);
    setModal(true);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(12);

    auto *title = new QLabel("New Conversation", this);
    title->setObjectName("dialogTitle");
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);

    auto *label = new QLabel("Username", this);
    label->setObjectName("fieldLabel");
    layout->addWidget(label);

    usernameEdit = new QLineEdit(this);
    usernameEdit->setPlaceholderText("Enter username...");
    usernameEdit->setObjectName("usernameEdit");
    layout->addWidget(usernameEdit);

    auto *buttons = new QHBoxLayout();
    buttons->setSpacing(8);

    auto *createButton = new QPushButton("Create", this);
    auto *cancelButton = new QPushButton("Cancel", this);

    createButton->setObjectName("primaryButton");
    cancelButton->setObjectName("secondaryButton");

    connect(createButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);

    buttons->addWidget(createButton);
    buttons->addWidget(cancelButton);
    layout->addLayout(buttons);

    setStyleSheet(R"(
        QDialog {
            background-color: #07111f;
            color: #e8f1ff;
        }

        QLabel#dialogTitle {
            color: #ffffff;
            font-size: 18px;
            font-weight: 800;
        }

        QLabel#fieldLabel {
            color: #b8c7dc;
            font-size: 13px;
            font-weight: 600;
        }

        QLineEdit#usernameEdit {
            background-color: #0d1a2b;
            color: #e8f1ff;
            border: 1px solid #24415f;
            border-radius: 10px;
            padding: 10px 12px;
            font-size: 14px;
        }

        QLineEdit#usernameEdit:focus {
            border: 1px solid #2f8cff;
            background-color: #101f33;
        }

        QLineEdit#usernameEdit::placeholder {
            color: #7f91aa;
        }

        QPushButton {
            border-radius: 10px;
            padding: 10px 14px;
            font-weight: 700;
            font-size: 14px;
        }

        QPushButton#primaryButton {
            background-color: #145c99;
            color: white;
            border: 1px solid #1f79c8;
        }

        QPushButton#primaryButton:hover {
            background-color: #1b6fb8;
        }

        QPushButton#secondaryButton {
            background-color: #101b2c;
            color: #d8e6f7;
            border: 1px solid #263d5b;
        }

        QPushButton#secondaryButton:hover {
            background-color: #17263d;
        }
    )");
}

QString NewConversationDialog::username() const
{
    return usernameEdit->text().trimmed();
}
