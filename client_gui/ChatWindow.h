#ifndef CHATWINDOW_H
#define CHATWINDOW_H

#include <QWidget>
#include <QTcpSocket>
#include <QTextBrowser>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QByteArray>
#include "../common/Common.h"

class ChatWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ChatWindow(QWidget *parent = nullptr);
    ~ChatWindow();

private slots:
    void onConnected();
    void onReadyRead();
    void onSendClicked();
    void onError(QAbstractSocket::SocketError socketError);

private:
    QTcpSocket *socket;
    QTextBrowser *chatDisplay;
    QLineEdit *messageInput;
    QPushButton *sendButton;
    QByteArray receiveBuffer;
    int localClientFd;
    int assignedClientId;
    int lastRemoteClientFd;
};

#endif // CHATWINDOW_H