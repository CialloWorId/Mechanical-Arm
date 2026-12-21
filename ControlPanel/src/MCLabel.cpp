#include "MCLabel.h"

#include <QStyle>

MCLabel::MCLabel(QWidget *parent): QLabel(parent)
{
    textColor = Qt::white;
}

void MCLabel::setTextColor(QColor color)
{
    textColor = color;
}

void MCLabel::paintEvent(QPaintEvent *event)
{
    // 让 QSS 正常绘制按钮的背景、边框
    QStyleOption opt;
    opt.initFrom(this);
    QPainter painter(this);
    style()->drawPrimitive(QStyle::PE_Widget, &opt, &painter, this);

    const Qt::Alignment align = QStyle::visualAlignment(layoutDirection(), alignment());

    // 画阴影文字
    painter.setPen(QColor(63, 63, 63));
    painter.setFont(font());
    painter.drawText(rect().adjusted(2, 2, 2, 2), align, text());

    // 画正常的文字
    painter.setPen(textColor);
    painter.drawText(rect(), align, text());
}
