#ifndef MCLABEL_H
#define MCLABEL_H

#include <QLabel>
#include <QPainter>
#include <QStyleOption>

class MCLabel: public QLabel
{
    Q_OBJECT
public:
    explicit MCLabel(QWidget *parent = nullptr);
    void setTextColor(QColor color);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QColor textColor;
};

#endif // MCLABEL_H
