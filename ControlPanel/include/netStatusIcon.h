#ifndef NETSTATUSICON_H
#define NETSTATUSICON_H

#include <QLabel>
#include <QList>
#include <QTimer>

enum class netStatus
{
    CONNECTING,
    UNCONNECTED,
    CONNECTED_DELAY_1,
    CONNECTED_DELAY_2,
    CONNECTED_DELAY_3,
    CONNECTED_DELAY_4,
    CONNECTED_DELAY_5
};

class netStatusIcon: public QLabel
{
    Q_OBJECT
public:
    explicit netStatusIcon(QWidget *parent = nullptr);
    void setStatus(netStatus status);

private:
    QTimer *connectTimer;
    QList<QString> path;
    int pathIndex;
    int pathDirection;
};

#endif // NETSTATUSICON_H
