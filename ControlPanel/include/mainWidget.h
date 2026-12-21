#ifndef MAINWIDGET_H
#define MAINWIDGET_H

#include <QWidget>
#include <QTcpSocket>
#include <QTimer>
#include <QQueue>

QT_BEGIN_NAMESPACE
namespace Ui {
class mainWidget;
}
QT_END_NAMESPACE

class mainWidget : public QWidget
{
    Q_OBJECT

public:
    explicit mainWidget(QWidget *parent = nullptr);
    ~mainWidget() override;

protected:
    void mousePressEvent(QMouseEvent *event) override;

private slots:
    void on_btn_Clean_clicked();
    void on_btn_Connect_clicked();
    void on_btnDisconnect_clicked();
    void on_btn_Claw_toggled(bool checked);
    void on_btn_Reset_clicked();
    void readAndSend();
    void delayCount();

private:
    void startConnect();

private:
    Ui::mainWidget *ui;
    QTcpSocket *socket;
    QTimer *beatTimer;
    QTimer *timeOutTimer;
    QTimer *pingTimer;
    QString hostName;
    quint16 port;
    bool isConnecting, manualDisConnect;
    int isPing;
    bool waitPingAnswer;
    QQueue<int> delayQueue;
    qint64 lastPing;
    QByteArray recvBuffer;
};
#endif // MAINWIDGET_H
