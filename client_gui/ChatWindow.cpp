#include "ChatWindow.h"
#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QFrame>
#include <QHostAddress>
#include <QLabel>
#include <QMessageBox>
#include <QRegularExpression>
#include <QTextCursor>

namespace {
struct WireHeader
{
    int type;
    int fromID;
    int toID;
    quint32 contentLen;
};

static QString makeSystemTip(const QString& text)
{
    return QString(
        "<div style='margin:10px 0 12px 0; text-align:center; color:#8a8f98; font-size:12px;'>"
        "<span style='display:inline-block; background:#eef1f5; border:1px solid #e1e5ea; padding:4px 12px; border-radius:999px;'>%1</span>"
        "</div>")
        .arg(text.toHtmlEscaped());
}

static QString makeTimeTip(const QString& text)
{
    return QString(
        "<div style='margin:0 0 10px 0; text-align:center; color:#a0a6af; font-size:11px; letter-spacing:0.4px;'>%1</div>")
        .arg(text.toHtmlEscaped());
}

static QString makeBubble(const QString& text, bool outgoing, const QString& clientLabel)
{
    QString escaped = text.toHtmlEscaped();
    escaped.replace("\n", "<br/>");

    const QString bubbleColor = outgoing ? "#95ec69" : "#ffffff";
    const QString borderColor = outgoing ? "rgba(0,0,0,0.00)" : "#e1e5ea";
    const QString align = outgoing ? "right" : "left";
    const QString radius = outgoing ? "16px 6px 16px 16px" : "6px 16px 16px 16px";
    const QString fdText = clientLabel;

    if (outgoing) {
        return QString(
            "<table width='100%%' cellspacing='0' cellpadding='0' style='margin:8px 0;'>"
            "<tr>"
            "<td width='20%%'></td>"
            "<td align='right'>"
            "<div style='margin:0 0 4px 0; color:#8a8f98; font-size:11px; text-align:right;'>%1</div>"
            "<div style='display:inline-block; max-width:100%%; background:%2; border:1px solid %3; color:#1f1f1f; padding:10px 14px; border-radius:%4; font-size:14px; line-height:1.6; word-break:break-word; box-shadow:0 1px 0 rgba(0,0,0,0.03);'>%5</div>"
            "</td>"
            "</tr>"
            "</table>")
            .arg(fdText, bubbleColor, borderColor, radius, escaped);
    }

    return QString(
        "<table width='100%%' cellspacing='0' cellpadding='0' style='margin:8px 0;'>"
        "<tr>"
        "<td align='left'>"
        "<div style='margin:0 0 4px 0; color:#8a8f98; font-size:11px;'>%1</div>"
        "<div style='display:inline-block; max-width:100%%; background:%2; border:1px solid %3; color:#1f1f1f; padding:10px 14px; border-radius:%4; font-size:14px; line-height:1.6; word-break:break-word; box-shadow:0 1px 0 rgba(0,0,0,0.03);'>%5</div>"
        "</td>"
        "<td width='20%%'></td>"
        "</tr>"
        "</table>")
        .arg(fdText, bubbleColor, borderColor, radius, escaped);
}
}

ChatWindow::ChatWindow(QWidget *parent) : QWidget(parent), localClientFd(-1), assignedClientId(-1), lastRemoteClientFd(-1)
{
    setWindowTitle("聊天室客户端");
    resize(640, 820);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(14, 14, 14, 14);
    mainLayout->setSpacing(14);

    QFrame *infoFrame = new QFrame(this);
    infoFrame->setObjectName("InfoFrame");
    QHBoxLayout *infoLayout = new QHBoxLayout(infoFrame);
    infoLayout->setContentsMargins(18, 12, 18, 12);
    infoLayout->setSpacing(10);

    QLabel *pidLabel = new QLabel(infoFrame);
    QLabel *fdLabel = new QLabel(infoFrame);
    QLabel *tipLabel = new QLabel("输入 \\+用户ID 可私聊", infoFrame);
    pidLabel->setObjectName("PidLabel");
    fdLabel->setObjectName("FdLabel");
    tipLabel->setObjectName("TipLabel");

    pidLabel->setText(QString("进程号: %1").arg(QCoreApplication::applicationPid()));
    fdLabel->setText("clientid: 连接中...");

    infoLayout->addWidget(pidLabel);
    infoLayout->addWidget(fdLabel);
    infoLayout->addStretch();
    infoLayout->addWidget(tipLabel);

    QFrame *chatFrame = new QFrame(this);
    chatFrame->setObjectName("ChatFrame");
    QVBoxLayout *chatLayout = new QVBoxLayout(chatFrame);
    chatLayout->setContentsMargins(0, 0, 0, 0);

    chatDisplay = new QTextBrowser(chatFrame);
    chatDisplay->setFrameShape(QFrame::NoFrame);
    chatDisplay->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    chatDisplay->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    chatDisplay->setFocusPolicy(Qt::NoFocus);
    chatDisplay->setUndoRedoEnabled(false);
    chatDisplay->setAcceptRichText(true);
    chatDisplay->setTextInteractionFlags(Qt::TextBrowserInteraction);
    chatDisplay->setStyleSheet(
        "QTextBrowser { background: transparent; border: none; padding: 18px 20px; color: #1f1f1f; }"
    );
    chatLayout->addWidget(chatDisplay);

    QFrame *composerFrame = new QFrame(this);
    composerFrame->setObjectName("ComposerFrame");
    QHBoxLayout *bottomLayout = new QHBoxLayout(composerFrame);
    bottomLayout->setContentsMargins(16, 14, 16, 14);
    bottomLayout->setSpacing(12);

    messageInput = new QLineEdit(composerFrame);
    messageInput->setPlaceholderText("按 Enter 发送，输入 \\+用户ID 可私聊");
    messageInput->setMinimumHeight(42);

    sendButton = new QPushButton("发送", composerFrame);
    sendButton->setCursor(Qt::PointingHandCursor);
    sendButton->setFixedSize(96, 42);

    bottomLayout->addWidget(messageInput, 1);
    bottomLayout->addWidget(sendButton, 0, Qt::AlignVCenter);

    mainLayout->addWidget(infoFrame);
    mainLayout->addWidget(chatFrame, 1);
    mainLayout->addWidget(composerFrame);

    setStyleSheet(
        "QWidget { background: #e9edf2; font-family: 'Noto Sans CJK SC', 'Microsoft YaHei', sans-serif; font-size: 14px; }"
        "QFrame#InfoFrame { background: #f8fafc; border-radius: 16px; border: 1px solid rgba(0,0,0,0.04); }"
        "QFrame#ChatFrame { background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #f8fafc, stop:1 #eef2f6); border-radius: 22px; border: 1px solid rgba(0,0,0,0.04); }"
        "QFrame#ComposerFrame { background: rgba(255,255,255,0.96); border-radius: 22px; border: 1px solid rgba(0,0,0,0.04); }"
        "QLabel { color: #1f1f1f; }"
        "QLabel#PidLabel, QLabel#FdLabel { color: #4b5563; font-weight: 700; }"
        "QLabel#TipLabel { color: #7b8490; }"
        "QLineEdit { background: #f8fafc; border: 1px solid #d8dde6; border-radius: 21px; padding: 11px 16px; color: #1f1f1f; }"
        "QLineEdit:focus { border: 1px solid #0bbf68; background: #ffffff; }"
        "QPushButton { background: #07c160; color: #ffffff; border: none; border-radius: 21px; font-weight: 800; }"
        "QPushButton:hover { background: #06b358; }"
        "QPushButton:pressed { background: #059c4c; }"
        "QScrollBar:vertical { background: transparent; width: 10px; margin: 6px 2px 6px 2px; }"
        "QScrollBar::handle:vertical { background: rgba(0,0,0,0.18); min-height: 28px; border-radius: 5px; }"
        "QScrollBar::handle:vertical:hover { background: rgba(0,0,0,0.28); }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }"
    );

    socket = new QTcpSocket(this);

    connect(socket, &QTcpSocket::connected, this, &ChatWindow::onConnected);
    connect(socket, &QTcpSocket::readyRead, this, &ChatWindow::onReadyRead);
    connect(socket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::errorOccurred), this, &ChatWindow::onError);
    connect(sendButton, &QPushButton::clicked, this, &ChatWindow::onSendClicked);
    connect(messageInput, &QLineEdit::returnPressed, this, &ChatWindow::onSendClicked);

    QString ip = SERVER_IP;
    int port = SERVER_PORT;

    chatDisplay->append(makeTimeTip(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm")));
    chatDisplay->append(makeSystemTip("正在连接到服务器 " + ip + ":" + QString::number(port)));
    socket->connectToHost(QHostAddress(ip), port);
}

ChatWindow::~ChatWindow()
{
    if (socket->isOpen()) {
        socket->close();
    }
}

void ChatWindow::onConnected()
{
    localClientFd = static_cast<int>(socket->socketDescriptor());
    QLabel *fdLabel = findChild<QLabel*>("FdLabel");
    if (fdLabel) {
        fdLabel->setText("clientid: 等待分配...");
    }
    chatDisplay->append(makeSystemTip("已连接到服务器"));
}

void ChatWindow::onReadyRead()
{
    receiveBuffer.append(socket->readAll());

    while (true) {
        if (receiveBuffer.size() < static_cast<int>(sizeof(WireHeader))) {
            return;
        }

        WireHeader header;
        memcpy(&header, receiveBuffer.constData(), sizeof(WireHeader));

        if (header.contentLen > BUF_SIZE) {
            chatDisplay->append(makeSystemTip("收到非法消息，已丢弃当前数据"));
            receiveBuffer.clear();
            return;
        }

        const int packetSize = static_cast<int>(sizeof(WireHeader) + header.contentLen);
        if (receiveBuffer.size() < packetSize) {
            return;
        }

        QByteArray content = receiveBuffer.mid(sizeof(WireHeader), header.contentLen);
        receiveBuffer.remove(0, packetSize);
        lastRemoteClientFd = header.fromID;

        if (!content.isEmpty() && content.endsWith('\0')) {
            content.chop(1);
        }

        QString messageText = QString::fromUtf8(content.constData());

        if (header.fromID == 0) {
            QRegularExpression idPattern(QStringLiteral("聊天ID是：([0-9]+)"));
            QRegularExpressionMatch match = idPattern.match(messageText);
            if (match.hasMatch()) {
                assignedClientId = match.captured(1).toInt();
                QLabel *fdLabel = findChild<QLabel*>("FdLabel");
                if (fdLabel) {
                    fdLabel->setText(QString("clientid: %1").arg(assignedClientId));
                }
            }
            chatDisplay->append(makeBubble(messageText, false, QStringLiteral("系统")));
        } else {
            chatDisplay->append(makeBubble(messageText, false, QString("clientid %1").arg(lastRemoteClientFd)));
        }
        chatDisplay->append(makeTimeTip(QDateTime::currentDateTime().toString("hh:mm")));
        chatDisplay->moveCursor(QTextCursor::End);
    }
}

void ChatWindow::onSendClicked()
{
    QString text = messageInput->text();
    if (text.isEmpty()) {
        return;
    }

    Msg msg;
    memset(&msg, 0, sizeof(Msg));
    QByteArray utf8Text = text.toUtf8();
    strncpy(msg.content, utf8Text.constData(), BUF_SIZE - 1);

    if (socket->state() == QAbstractSocket::ConnectedState) {
        WireHeader header;
        header.type = msg.type;
        header.fromID = msg.fromID;
        header.toID = msg.toID;
        header.contentLen = static_cast<quint32>(utf8Text.size() + 1);

        QByteArray packet;
        packet.resize(static_cast<int>(sizeof(WireHeader) + header.contentLen));
        memcpy(packet.data(), &header, sizeof(WireHeader));
        memcpy(packet.data() + sizeof(WireHeader), utf8Text.constData(), utf8Text.size());
        packet[static_cast<int>(sizeof(WireHeader) + utf8Text.size())] = '\0';

        socket->write(packet);
        socket->flush();
        const QString localLabel = assignedClientId >= 0 ? QString("clientid %1").arg(assignedClientId) : QStringLiteral("clientid 连接中");
        chatDisplay->append(makeBubble(text, true, localLabel));
        chatDisplay->append(makeTimeTip(QDateTime::currentDateTime().toString("hh:mm")));
        chatDisplay->moveCursor(QTextCursor::End);
        messageInput->clear();
    } else {
        QMessageBox::warning(this, "错误", "未连接到服务器！");
    }
}

void ChatWindow::onError(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError)
    chatDisplay->append(makeSystemTip("网络错误: " + socket->errorString()));
}
