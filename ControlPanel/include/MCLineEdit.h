#ifndef MCLINEEDIT_H
#define MCLINEEDIT_H

#include <QLineEdit>
#include <QTimer>

class MCLineEdit: public QLineEdit
{
    Q_OBJECT
public:
    explicit MCLineEdit(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    void resetBlink();
    void toggleCursor();

    QTimer cursorTimer;
    bool cursorVisible = false;
};

#endif // MCLINEEDIT_H
