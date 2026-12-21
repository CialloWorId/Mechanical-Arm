#include "clickSoundFilter.h"

clickSoundFilter::clickSoundFilter(QObject *parent)
    : QObject{parent}
{
    clickSound = new QSoundEffect();
    clickSound->setSource(QUrl::fromUserInput(":/folder/res/sound/click.wav"));
    clickSound->setVolume(0.5);
}

bool clickSoundFilter::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress)
    {
        if (qobject_cast<QAbstractButton*>(obj) ||
            qobject_cast<QSlider*>(obj))
        {
            if (clickSound->status() == QSoundEffect::Ready)
            {
                clickSound->play();
            }
        }
    }
    return QObject::eventFilter(obj, event);
}
