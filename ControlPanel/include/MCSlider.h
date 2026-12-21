#ifndef MCSLIDER_H
#define MCSLIDER_H

#include <QSlider>
#include <QStyle>
#include <QPainter>

class MCSlider : public QSlider
{
    Q_OBJECT

public:
    explicit MCSlider(QWidget *parent = nullptr);
    QString text();
    void setText(const QString &text);

protected:
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    QString sliderText;
    void setHovered(bool hovered);
};

#endif // MCSLIDER_H
