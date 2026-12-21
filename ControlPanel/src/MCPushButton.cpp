#include "MCPushButton.h"

MCPushButton::MCPushButton(QWidget *parent): QPushButton(parent)
{
}

void MCPushButton::paintEvent(QPaintEvent *event)
{
    // 让 QSS 正常绘制按钮的背景、边框
    QStyleOption opt;
    opt.initFrom(this);
    QPainter painter(this);
    style()->drawPrimitive(QStyle::PE_Widget, &opt, &painter, this);

    // 画阴影文字
    painter.setPen(QColor(63, 63, 63));
    painter.setFont(font());
    painter.drawText(rect().adjusted(2, 2, 2, 2), Qt::AlignCenter, text());

    // 画正常的白色文字
    painter.setPen(Qt::white);
    painter.drawText(rect(), Qt::AlignCenter, text());
}
