#include "ui/IconButton.h"

#include "ui/Theme.h"

#include <QPainter>
#include <QPainterPath>

IconButton::IconButton(const QString &iconName, const QString &tooltip, bool compact,
                       QWidget *parent)
    : QAbstractButton(parent)
    , m_iconName(iconName)
    , m_compact(compact)
{
    setCursor(Qt::PointingHandCursor);
    setToolTip(tooltip);
    setFixedSize(sizeHint());
}

void IconButton::setIconName(const QString &name)
{
    if (m_iconName == name)
        return;
    m_iconName = name;
    update();
}

void IconButton::setIconColor(const QColor &color)
{
    m_iconColor = color;
    m_hasCustomColor = true;
    update();
}

void IconButton::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    update();
}

QSize IconButton::sizeHint() const
{
    const int side = m_compact ? 30 : 34;
    return {side, side};
}

void IconButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF area = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    const qreal radius = Theme::RadiusSmall;

    QColor background(Qt::transparent);
    if (m_active) {
        background = Theme::Accent;
    } else if (m_hovered) {
        background = Theme::SurfaceHover;
    }

    if (background.alpha() > 0) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(background);
        painter.drawRoundedRect(area, radius, radius);
    }

    QColor color = m_iconColor;
    if (!m_hasCustomColor)
        color = m_active ? QColor(Qt::white) : Theme::TextSecondary;

    const int iconSize = m_compact ? 16 : 18;
    const QPixmap pixmap = Theme::iconPixmap(m_iconName, color, iconSize,
                                             devicePixelRatioF());
    if (!pixmap.isNull()) {
        const QSize logical(iconSize, iconSize);
        const QRect target(QPoint((width() - logical.width()) / 2,
                                  (height() - logical.height()) / 2),
                           logical);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawPixmap(target, pixmap);
    }
}

void IconButton::enterEvent(QEnterEvent *event)
{
    m_hovered = true;
    update();
    QAbstractButton::enterEvent(event);
}

void IconButton::leaveEvent(QEvent *event)
{
    m_hovered = false;
    update();
    QAbstractButton::leaveEvent(event);
}
