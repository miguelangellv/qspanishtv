#include "ui/PillButton.h"

#include "ui/Theme.h"

#include <QFontMetrics>
#include <QPainter>

PillButton::PillButton(const QString &text, const QString &iconName, Style style,
                       QWidget *parent)
    : QAbstractButton(parent)
    , m_iconName(iconName)
    , m_style(style)
{
    setText(text);
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(36);
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
}

void PillButton::setIconName(const QString &name)
{
    if (m_iconName == name)
        return;
    m_iconName = name;
    updateGeometry();
    update();
}

void PillButton::setStyle(Style style)
{
    if (m_style == style)
        return;
    m_style = style;
    update();
}

QSize PillButton::sizeHint() const
{
    QFontMetrics metrics(Theme::font(12, QFont::Medium));
    int width = metrics.horizontalAdvance(text()) + 28;
    if (!m_iconName.isEmpty())
        width += 16 + 7;
    return {qMax(36, width), 36};
}

void PillButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const bool primary = m_style == Style::Primary;
    const QRectF area = rect().adjusted(0.5, 0.5, -0.5, -0.5);

    QColor background;
    if (primary)
        background = m_hovered ? Theme::AccentHover : Theme::Accent;
    else
        background = m_hovered ? Theme::SurfaceHover : Theme::SurfaceRaised;

    QColor border = Qt::transparent;
    if (!primary)
        border = Theme::Border;

    if (background.alpha() > 0) {
        painter.setPen(border.alpha() > 0 ? QPen(border, 1.0) : Qt::NoPen);
        painter.setBrush(background);
        painter.drawRoundedRect(area, Theme::RadiusSmall, Theme::RadiusSmall);
    }

    const QColor textColor = primary ? QColor(Qt::white) : Theme::Text;
    const QFont labelFont = Theme::font(12, QFont::Medium);
    painter.setFont(labelFont);
    const QFontMetrics metrics(labelFont);

    int contentWidth = metrics.horizontalAdvance(text());
    if (!m_iconName.isEmpty())
        contentWidth += 16 + 7;

    int x = (width() - contentWidth) / 2;
    const int centerY = height() / 2;

    if (!m_iconName.isEmpty()) {
        const QPixmap pixmap = Theme::iconPixmap(m_iconName, textColor, 16,
                                                 devicePixelRatioF());
        if (!pixmap.isNull()) {
            const int iconY = centerY - 8;
            painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            painter.drawPixmap(QRect(x, iconY, 16, 16), pixmap);
        }
        x += 16 + 7;
    }

    painter.setPen(textColor);
    painter.drawText(QRect(x, 0, width() - x, height()),
                     Qt::AlignLeft | Qt::AlignVCenter, text());
}

void PillButton::enterEvent(QEnterEvent *event)
{
    m_hovered = true;
    update();
    QAbstractButton::enterEvent(event);
}

void PillButton::leaveEvent(QEvent *event)
{
    m_hovered = false;
    update();
    QAbstractButton::leaveEvent(event);
}
