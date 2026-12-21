#include "MCSlider.h"

MCSlider::MCSlider(QWidget *parent)
    : QSlider(parent)
{
}

QString MCSlider::text()
{
    return sliderText;
}

void MCSlider::setText(const QString &text)
{
    sliderText = text;
    update();
}

void MCSlider::enterEvent(QEnterEvent *event)
{
    QSlider::enterEvent(event);
    setHovered(true);
}

void MCSlider::leaveEvent(QEvent *event)
{
    QSlider::leaveEvent(event);
    setHovered(false);
}

void MCSlider::paintEvent(QPaintEvent *event)
{
    QSlider::paintEvent(event);
    QPainter painter(this);

    // 画阴影文字
    painter.setPen(Qt::black);
    painter.setFont(font());
    painter.drawText(rect().adjusted(2, 2, 2, 2), Qt::AlignCenter, sliderText);

    // 画正常的白色文字
    painter.setPen(Qt::white);
    painter.drawText(rect(), Qt::AlignCenter, sliderText);
}

void MCSlider::setHovered(bool hovered)
{
    // 给QSlider设置动态属性"hovered"
    // 通过QSS"QSlider[hovered="true"]::handle"样式表即可在鼠标进入QSlider时就控制handle
    if (property("hovered").toBool() == hovered)
    {
        return;
    }
    setProperty("hovered", hovered);
    style()->unpolish(this);
    style()->polish(this);  // 重新匹配样式表
    update();               // 重绘
}