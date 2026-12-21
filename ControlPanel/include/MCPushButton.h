#ifndef MCPUSHBUTTON_H
#define MCPUSHBUTTON_H

#include <QPushButton>
#include <QPainter>
#include <QStyleOption>

class MCPushButton: public QPushButton
{
    Q_OBJECT
public:
    explicit MCPushButton(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
};

#endif // MCPUSHBUTTON_H
