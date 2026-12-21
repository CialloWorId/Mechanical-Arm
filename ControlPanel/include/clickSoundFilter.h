#ifndef CLICKSOUNDFILTER_H
#define CLICKSOUNDFILTER_H

#include <QObject>
#include <QEvent>
#include <QAbstractButton>
#include <QSlider>
#include <QTabBar>
#include <QSoundEffect>
#include <QApplication>
#include <QUrl>

class clickSoundFilter : public QObject
{
    Q_OBJECT
public:
    explicit clickSoundFilter(QObject *parent = nullptr);

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    QSoundEffect *clickSound;
};

#endif // CLICKSOUNDFILTER_H
