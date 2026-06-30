#ifndef NEWCONVERSATIONDIALOG_H
#define NEWCONVERSATIONDIALOG_H

#include <QDialog>

class QLineEdit;

class NewConversationDialog : public QDialog
{
    Q_OBJECT

public:
    explicit NewConversationDialog(QWidget *parent = nullptr);

    QString username() const;

private:
    QLineEdit *usernameEdit;
};

#endif
