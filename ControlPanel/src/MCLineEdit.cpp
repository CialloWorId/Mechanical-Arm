#include "MCLineEdit.h"

#include <QApplication>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyleOptionFrame>

MCLineEdit::MCLineEdit(QWidget *parent): QLineEdit(parent)
{
    cursorTimer.setSingleShot(false);
    cursorTimer.setInterval(qMax(100, QApplication::cursorFlashTime() / 2));
    connect(&cursorTimer, &QTimer::timeout, this, &MCLineEdit::toggleCursor);
    connect(this, &QLineEdit::cursorPositionChanged, this, &MCLineEdit::resetBlink);
    connect(this, &QLineEdit::textChanged, this, &MCLineEdit::resetBlink);
}

void MCLineEdit::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    const QPalette pal = palette();

    QStyleOptionFrame panel;
    initStyleOption(&panel);
    style()->drawPrimitive(QStyle::PE_PanelLineEdit, &panel, &painter, this);

    QRect contentRect = style()->subElementRect(QStyle::SE_LineEditContents, &panel, this);
    contentRect = contentRect.marginsRemoved(textMargins());
    painter.setClipRect(contentRect);

    const QFontMetrics fm = fontMetrics();
    const int textHeight = fm.height();
    const int textTop = contentRect.y() + (contentRect.height() - textHeight) / 2;

    Qt::Alignment hAlign = alignment() & Qt::AlignHorizontal_Mask;
    if (hAlign == 0)
        hAlign = Qt::AlignLeft;
    const Qt::Alignment visualAlign = QStyle::visualAlignment(layoutDirection(), hAlign);

    painter.setFont(font());

    auto drawShadowedText = [&painter](const QRect &rect, Qt::Alignment align,
                                       const QString &str, const QColor &color) {
        if (color.alpha() == 0)
            return;
        painter.setPen(QColor(63, 63, 63));
        painter.drawText(rect.adjusted(2, 2, 2, 2), align, str);
        painter.setPen(color);
        painter.drawText(rect, align, str);
    };

    // 输入提示
    if (text().isEmpty() && !placeholderText().isEmpty() && !isReadOnly() && isEnabled()) {
        const QString elidedText = fm.elidedText(placeholderText(), Qt::ElideRight, contentRect.width());
        painter.setPen(pal.color(QPalette::PlaceholderText));
        painter.drawText(QRect(contentRect.x(), textTop, contentRect.width(), textHeight),
                         visualAlign | Qt::AlignVCenter, elidedText);
    }

    const QString shown = displayText();
    const int textWidth = fm.horizontalAdvance(shown);
    const int cursorIndex = qBound(0, cursorPosition(), shown.length());
    const int cursorOffset = fm.horizontalAdvance(shown.left(cursorIndex));

    int textStartX = contentRect.x();
    int hOffset = 0;
    if (textWidth <= contentRect.width()) {
        switch (visualAlign & Qt::AlignHorizontal_Mask) {
        case Qt::AlignRight:
            textStartX = contentRect.right() - textWidth + 1;
            break;
        case Qt::AlignHCenter:
            textStartX = contentRect.x() + (contentRect.width() - textWidth) / 2;
            break;
        default:
            break;
        }
    } else {
        if (cursorOffset > contentRect.width() - 2)
            hOffset = cursorOffset - contentRect.width() + 2;
        hOffset = qBound(0, hOffset, qMax(0, textWidth - contentRect.width() + 2));
    }

    const QRect textRect(textStartX - hOffset, textTop, textWidth + 2, textHeight);

    if (!shown.isEmpty()) {
        drawShadowedText(textRect, Qt::AlignLeft | Qt::AlignVCenter, shown,
                         pal.color(QPalette::Text));

        // 选中文本高亮
        if (hasSelectedText()) {
            const int selStart = selectionStart();
            const int selLen = selectedText().length();
            if (selLen > 0) {
                const int selX1 = textStartX + fm.horizontalAdvance(shown.left(selStart)) - hOffset;
                const int selX2 = textStartX + fm.horizontalAdvance(shown.left(selStart + selLen)) - hOffset;
                const QRect selRect(selX1, textTop, selX2 - selX1, textHeight);

                painter.save();
                painter.setClipRect(contentRect);
                painter.fillRect(selRect, pal.color(QPalette::Highlight));
                painter.setClipRect(selRect.intersected(contentRect));
                painter.setPen(pal.color(QPalette::HighlightedText));
                painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, shown);
                painter.restore();
            }
        }
    }

    // 横向闪烁光标
    if (hasFocus() && isEnabled() && !isReadOnly() && cursorVisible && !hasSelectedText()) {
        const int cursorX = textStartX + cursorOffset - hOffset;
        const int baseline = textTop + fm.ascent();
        const int cursorWidth = qMax(8, fm.horizontalAdvance('0'));
        const int cursorHeight = qMax(2, fm.height() / 12);
        int cursorY = baseline + 2;
        if (cursorY + cursorHeight > contentRect.bottom() + 1)
            cursorY = contentRect.bottom() + 1 - cursorHeight;

        painter.fillRect(QRect(cursorX, cursorY, cursorWidth, cursorHeight),
                         pal.color(QPalette::Text));
    }
}

void MCLineEdit::focusInEvent(QFocusEvent *event)
{
    QLineEdit::focusInEvent(event);
    resetBlink();
}

void MCLineEdit::focusOutEvent(QFocusEvent *event)
{
    QLineEdit::focusOutEvent(event);
    cursorTimer.stop();
    cursorVisible = false;
    update();
}

void MCLineEdit::keyPressEvent(QKeyEvent *event)
{
    QLineEdit::keyPressEvent(event);
    resetBlink();
}

void MCLineEdit::mousePressEvent(QMouseEvent *event)
{
    QLineEdit::mousePressEvent(event);
    resetBlink();
}

void MCLineEdit::resetBlink()
{
    if (!hasFocus() || isReadOnly() || !isEnabled()) {
        cursorTimer.stop();
        cursorVisible = false;
        update();
        return;
    }

    cursorVisible = true;
    const int flashTime = QApplication::cursorFlashTime();
    if (flashTime > 0) {
        cursorTimer.setInterval(qMax(100, flashTime / 2));
        cursorTimer.start();
    } else {
        cursorTimer.stop();
    }
    update();
}

void MCLineEdit::toggleCursor()
{
    cursorVisible = !cursorVisible;
    update();
}
