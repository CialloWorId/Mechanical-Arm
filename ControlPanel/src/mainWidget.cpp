#include "mainWidget.h"
#include "ui_mainWidget.h"
#include <QString>
#include <QHostAddress>
#include <QMouseEvent>
#include <QWindow>
#include <QDateTime>
#include <QDebug>
#include <QMetaEnum>
#include <QPixmap>
#include <utility>

#define CLAW_OPEN   false
#define CLAW_CLOSE  true

mainWidget::mainWidget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::mainWidget)
{
    ui->setupUi(this);
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowSystemMenuHint);
    setAttribute(Qt::WA_TranslucentBackground, true);

    ui->label_Icon->setPixmap(QPixmap(":/folder/res/background/robot_icon.png")
                                  .scaled(32, 32, Qt::KeepAspectRatio, Qt::SmoothTransformation));

    socket = new QTcpSocket(this);
    socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);

    beatTimer = new QTimer(this);
    beatTimer->setTimerType(Qt::PreciseTimer);
    beatTimer->setInterval(50);
    beatTimer->start();

    timeOutTimer = new QTimer(this);
    timeOutTimer->setSingleShot(true);

    pingTimer = new QTimer(this);
    pingTimer->setSingleShot(true);
    pingTimer->setInterval(1500);

    isConnecting = false;
    manualDisConnect = false;
    isPing = 0;
    lastPing = 0;
    waitPingAnswer = false;

    ui->slider_AngleBase->setText("底座目标角: 0.0°");
    ui->slider_AngleJoint1->setText("关节1目标角: 0.0°");
    ui->slider_AngleJoint2->setText("关节2目标角: 0.0°");
    ui->slider_AngleJoint3->setText("关节3目标角: 0.0°");

    connect(beatTimer, &QTimer::timeout, this, &mainWidget::readAndSend);

    /* 连接成功 */
    connect(socket, &QTcpSocket::connected, this,
            [this]()->void {
                isConnecting = false;
                manualDisConnect = false;
                isPing = 0;
                waitPingAnswer = false;
                delayQueue.clear();
                recvBuffer.clear();
                timeOutTimer->stop();
                ui->label_ConnectStatus->setText("已连接");
                ui->label_NetStatus->setStatus(netStatus::CONNECTED_DELAY_5);
            });
    /* 连接断开 */
    connect(socket, &QTcpSocket::disconnected, this,
            [this]()->void {
                isPing = 0;
                waitPingAnswer = false;
                delayQueue.clear();
                recvBuffer.clear();
                if (pingTimer->isActive())
                {
                    pingTimer->stop();
                }
                /* 正在连接时进disconnect可能是连接时用户主动断开、连接失败、自动重连，这里不处理防止覆盖 */
                if (isConnecting)
                {
                    return;
                }
                if (manualDisConnect)
                {
                    manualDisConnect = false;
                    ui->label_ConnectStatus->setText("已断开");
                    ui->label_NetStatus->setStatus(netStatus::UNCONNECTED);
                    qInfo() << "用户断开连接";
                    return;
                }
                /* ping超时和连接丢失自动重连 */
                isConnecting = true;
                ui->label_ConnectStatus->setText("正在重连");
                ui->label_NetStatus->setStatus(netStatus::CONNECTING);
                timeOutTimer->stop();
                QTimer::singleShot(0, this, [this]()->void { startConnect(); });
            });
    /* 发生错误 */
    connect(socket, &QTcpSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError error) {
                const QString errorName = QMetaEnum::fromType<QAbstractSocket::SocketError>().valueToKey(error);

                /* 正在连接时发送错误记为连接失败，否则记为连接丢失 */
                if (isConnecting)
                {
                    timeOutTimer->stop();
                    if (socket->state() != QAbstractSocket::UnconnectedState)
                    {
                        socket->abort();
                    }
                    isConnecting = false;
                    ui->label_ConnectStatus->setText("连接失败");
                    ui->label_NetStatus->setStatus(netStatus::UNCONNECTED);

                    qWarning() << "连接失败:"
                               << "error=" << errorName
                               << "code=" << static_cast<int>(error)
                               << "message=" << socket->errorString()
                               << "host=" << ui->lineEdit_IP_or_mDNS->text()
                               << "port=" << ui->lineEdit_Port->text();
                }
                else
                {
                    qWarning() << "连接错误，自动重连:"
                               << "error=" << errorName
                               << "code=" << static_cast<int>(error)
                               << "message=" << socket->errorString()
                               << "state=" << socket->state();
                    manualDisConnect = false;
                    if (socket->state() != QAbstractSocket::UnconnectedState)
                    {
                        socket->abort();
                    }
                }
            });
    /* 连接超时 */
    connect(timeOutTimer, &QTimer::timeout, this,
            [this]()->void {
                if (!isConnecting)
                {
                    return;
                }
                if (socket->state() != QAbstractSocket::UnconnectedState)
                {
                    socket->abort();
                }
                isConnecting = false;
                ui->label_ConnectStatus->setText("连接失败");
                ui->label_NetStatus->setStatus(netStatus::UNCONNECTED);
                qWarning() << "连接超时，终止连接";
            });
    /* ping超时 */
    connect(pingTimer, &QTimer::timeout, this,
           [this]()->void {
                qWarning() << "ping超时，断开自动重连";
                waitPingAnswer = false;
                manualDisConnect = false;
                if (socket->state() != QAbstractSocket::UnconnectedState)
                {
                    socket->abort();
                }
    });

    connect(socket, &QTcpSocket::readyRead, this, &mainWidget::delayCount);
}

mainWidget::~mainWidget()
{
    delete ui;
}

void mainWidget::on_btn_Clean_clicked()
{
    ui->lineEdit_IP_or_mDNS->clear();
    ui->lineEdit_Port->clear();
}

void mainWidget::on_btn_Connect_clicked()
{
    /* 不是未连接状态时忽略连接指令 */
    if (socket->state() != QAbstractSocket::UnconnectedState)
    {
        qDebug() << "非未连接状态忽略连接指令";
        return;
    }

    ui->label_ConnectStatus->setText("连接中");
    ui->label_NetStatus->setStatus(netStatus::CONNECTING);
    isConnecting = true;

    hostName = ui->lineEdit_IP_or_mDNS->text();
    port = ui->lineEdit_Port->text().toUShort();
    startConnect();
}

void mainWidget::startConnect()
{
    QHostAddress address;
    /* 根据QHostAddress是否解析成功选择用IP地址还是mDNS域名连接 */
    if (address.setAddress(hostName))
    {
        qInfo() << "用户通过IP地址发起连接";
        /* 先启动超时定时器再连接，防止立即失败后定时器再启动 */
        timeOutTimer->setInterval(5000);
        timeOutTimer->start();
        socket->connectToHost(address, port);
    }
    else
    {
        qInfo() << "用户通过mDNS域名发起连接";
        /* 先启动超时定时器再连接，防止立即失败后定时器再启动 */
        timeOutTimer->setInterval(20000);
        timeOutTimer->start();
        socket->connectToHost(hostName, port);
    }
}

void mainWidget::on_btnDisconnect_clicked()
{
    /* 未连接状态时忽略断开指令 */
    if (socket->state() == QAbstractSocket::UnconnectedState)
    {
        qDebug() << "未连接状态忽略断开指令";
        return;
    }
    /* 正在连接状态按下断开则停止连接 */
    if (isConnecting)
    {
        timeOutTimer->stop();
        if (socket->state() != QAbstractSocket::UnconnectedState)
        {
            socket->abort();
        }
        isConnecting = false;
        ui->label_ConnectStatus->setText("未连接");
        ui->label_NetStatus->setStatus(netStatus::UNCONNECTED);
        qInfo() << "用户终止连接";
        return;
    }
    /* 已连接状态发送急停指令后用disconnectFromHost等发送完指令再断开连接 */
    manualDisConnect = true;
    socket->disconnectFromHost();
}

void mainWidget::on_btn_Claw_toggled(bool checked)
{
    if (checked)
    {
        ui->btn_Claw->setText("夹爪: 张开");
    }
    else
    {
        ui->btn_Claw->setText("夹爪: 闭合");
    }
}

void mainWidget::on_btn_Reset_clicked()
{
    ui->btn_Claw->setChecked(false);
    ui->slider_AngleBase->setValue(0);
    ui->slider_AngleJoint1->setValue(0);
    ui->slider_AngleJoint2->setValue(0);
    ui->slider_AngleJoint3->setValue(0);
    ui->slider_AngleBase->setText("底座目标角: 0.0°");
    ui->slider_AngleJoint1->setText("关节1目标角: 0.0°");
    ui->slider_AngleJoint2->setText("关节2目标角: 0.0°");
    ui->slider_AngleJoint3->setText("关节3目标角: 0.0°");
}

void mainWidget::readAndSend()
{
    /* 更新UI界面 */
    int angleBase, angleJoint1, angleJoint2, angleJoint3;
    bool clawState;
    angleBase = ui->slider_AngleBase->value();
    angleJoint1 = ui->slider_AngleJoint1->value();
    angleJoint2 = ui->slider_AngleJoint2->value();
    angleJoint3 = ui->slider_AngleJoint3->value();
    clawState = ui->btn_Claw->isChecked();
    ui->slider_AngleBase->setText(QString("底座目标角: %1°").arg(angleBase/10.0, 0, 'f', 1));
    ui->slider_AngleJoint1->setText(QString("关节1目标角: %1°").arg(angleJoint1/10.0, 0, 'f', 1));
    ui->slider_AngleJoint2->setText(QString("关节2目标角: %1°").arg(angleJoint2/10.0, 0, 'f', 1));
    ui->slider_AngleJoint3->setText(QString("关节3目标角: %1°").arg(angleJoint3/10.0, 0, 'f', 1));

    if (socket->state() == QAbstractSocket::ConnectedState)
    {
        /* 控制每10次定时器溢出ping一次，近似500ms，如果有ping还没收到回应就跳过 */
        isPing = (isPing + 1) % 10;
        if (!isPing && !waitPingAnswer)
        {
            waitPingAnswer = true;
            pingTimer->start();
            lastPing = QDateTime::currentMSecsSinceEpoch();
            socket->write("ar ciallo! m");
            return;
        }

        QByteArray packet;
        packet.reserve(12);

        /* 帧头 "ar" */
        packet.append('a');
        packet.append('r');

        /* 追加一个 2 字节大端 uint16 */
        auto appendU16BE = [&packet](quint16 value) {
            packet.append(static_cast<char>((value >> 8) & 0xFF)); // 高字节
            packet.append(static_cast<char>(value & 0xFF));        // 低字节
        };

        appendU16BE(angleBase);
        appendU16BE(angleJoint1);
        appendU16BE(angleJoint2);
        appendU16BE(angleJoint3);

        // 夹爪 1 字节
        packet.append(static_cast<char>(clawState ? 1 : 0));

        // 帧尾 'm'
        packet.append('m');

        socket->write(packet);
    }
}

void mainWidget::delayCount()
{
    static const QByteArray expectedPing = QByteArrayLiteral("ciallo!");
    recvBuffer.append(socket->readAll());
    const qsizetype pos = recvBuffer.indexOf(expectedPing);
    if (pos >= 0)
    {
        /* 收到完整回应 */
        recvBuffer.remove(0, pos + expectedPing.size());
        pingTimer->stop();
        waitPingAnswer = false;
        const int delay = static_cast<int>(QDateTime::currentMSecsSinceEpoch() - lastPing);
        delayQueue.enqueue(delay);
        while (delayQueue.size() > 5)
        {
            delayQueue.dequeue();
        }

        int sum = 0;
        for (int value : std::as_const(delayQueue))
        {
            sum += value;
        }
        const int avgDelay = sum / delayQueue.size();

        if (avgDelay <= 15)
        {
            ui->label_NetStatus->setStatus(netStatus::CONNECTED_DELAY_5);
        }
        else if (avgDelay <= 40)
        {
            ui->label_NetStatus->setStatus(netStatus::CONNECTED_DELAY_4);
        }
        else if (avgDelay <= 80)
        {
            ui->label_NetStatus->setStatus(netStatus::CONNECTED_DELAY_3);
        }
        else if (avgDelay <= 150)
        {
            ui->label_NetStatus->setStatus(netStatus::CONNECTED_DELAY_2);
        }
        else
        {
            ui->label_NetStatus->setStatus(netStatus::CONNECTED_DELAY_1);
        }
    }
    else
    {
        /* 没匹配到完整回应时，只保留了末尾 6 字节，防止回应被拆包 */
        if (recvBuffer.size() > expectedPing.size() - 1)
            recvBuffer = recvBuffer.right(expectedPing.size() - 1);
    }
}

void mainWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton
        && windowHandle()
        && windowHandle()->startSystemMove()) {
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}