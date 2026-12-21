#include "netStatusIcon.h"

netStatusIcon::netStatusIcon(QWidget *parent): QLabel(parent)
{
    connectTimer = new QTimer(this);
    connectTimer->setInterval(100);
    path = {
        ":/folder/res/background/Server_Unreachable_2d_64.png",
        ":/folder/res/background/Server_Ping_1_2d_64.png",
        ":/folder/res/background/Server_Ping_2_2d_64.png",
        ":/folder/res/background/Server_Ping_3_2d_64.png",
        ":/folder/res/background/Server_Ping_4_2d_64.png",
        ":/folder/res/background/Server_Ping_5_2d_64.png",
        ":/folder/res/background/Server_Pinging_1_2d_64.png",
        ":/folder/res/background/Server_Pinging_2_2d_64.png",
        ":/folder/res/background/Server_Pinging_3_2d_64.png",
        ":/folder/res/background/Server_Pinging_4_2d_64.png",
        ":/folder/res/background/Server_Pinging_5_2d_64.png"
    };
    pathIndex = 6;
    pathDirection = 1;

    this->setFixedSize(32, 32);
    this->setStyleSheet(R"(
        QLabel {
            border: none;
            border-image: url(:/folder/res/background/Server_Unreachable_2d_64.png) 0 0 0 0 stretch stretch;
    })");

    /* CONNECTING状态时pinging背景1~5，5~1轮播，间隔100ms */
    connect(connectTimer, &QTimer::timeout, this,
            [this]()->void {
                this->setStyleSheet(
                    QStringLiteral(R"(
                    QLabel {
                        border: none;
                        border-image: url(%1) 0 0 0 0 stretch stretch;
                    })").arg(path[pathIndex])
                    );
                pathIndex += pathDirection;
                if (pathIndex >= 10)
                {
                    pathDirection = -1;
                }
                else if (pathIndex <= 6)
                {
                    pathDirection = 1;
                }
            });
}

void netStatusIcon::setStatus(netStatus status)
{
    if (status == netStatus::CONNECTING)
    {
        pathIndex = 6;
        pathDirection = 1;
        if (!connectTimer->isActive())
        {
            connectTimer->start();  // 启动CONNECTING背景轮播
        }
    }
    else
    {
        if (connectTimer->isActive())
        {
            connectTimer->stop();   // 关闭CONNECTING背景轮播
        }
        this->setStyleSheet(
            QStringLiteral(R"(
                QLabel {
                    border: none;
                    border-image: url(%1) 0 0 0 0 stretch stretch;
                })").arg(path[static_cast<int>(status) - 1])
            );
    }
}