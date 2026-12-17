#include "ui/SidebarChannelItem.h"

#include "ui/LogoCache.h"
#include "ui/Theme.h"

#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

SidebarChannelItem::SidebarChannelItem(const QVariantMap &channel, QWidget *parent)
    : QWidget(parent)
    , m_channel(channel)
{
    setFixedHeight(50);
    setCursor(Qt::PointingHandCursor);

    connect(&LogoCache::instance(), &LogoCache::loaded, this, [this](const QString &url) {
        if (m_channel.value(QStringLiteral("logoUrl")).toString() == url)
            update();
    });
}

void SidebarChannelItem::setCurrent(bool current)
{
    if (m_current == current)
        return;
    m_current = current;
    update();
}

void SidebarChannelItem::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF area = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    if (m_current || m_hovered) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_current ? Theme::SurfaceRaised : Theme::SurfaceHover);
        painter.drawRoundedRect(area, Theme::RadiusSmall, Theme::RadiusSmall);
    }

    if (m_current) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(Theme::Accent);
        painter.drawRoundedRect(QRectF(0, (height() - 20) / 2.0, 3, 20), 1.5, 1.5);
    }

    Theme::paintChannelBadge(painter, QRectF(12, (height() - 30) / 2.0, 30, 30), m_channel);

    const QFont nameFont = Theme::font(12, m_current ? QFont::DemiBold : QFont::Medium);
    painter.setFont(nameFont);
    painter.setPen(m_current ? Theme::Text : Theme::TextSecondary);
    const QFontMetrics nameMetrics(nameFont);

    const int textX = 52;
    const int textWidth = width() - textX - 26;
    const QString name = nameMetrics.elidedText(
        m_channel.value(QStringLiteral("name")).toString(), Qt::ElideRight, textWidth);
    painter.drawText(QRect(textX, 9, textWidth, 17), Qt::AlignLeft | Qt::AlignVCenter, name);

    painter.setFont(Theme::font(9));
    painter.setPen(Theme::Muted);
    const QString category = QFontMetrics(Theme::font(9)).elidedText(
        m_channel.value(QStringLiteral("category")).toString(), Qt::ElideRight, textWidth);
    painter.drawText(QRect(textX, 26, textWidth, 13), Qt::AlignLeft | Qt::AlignVCenter, category);

    painter.setPen(Qt::NoPen);
    painter.setBrush(Theme::Green);
    painter.drawEllipse(QPointF(width() - 16, height() / 2.0), 3, 3);
}

void SidebarChannelItem::enterEvent(QEnterEvent *event)
{
    m_hovered = true;
    update();
    QWidget::enterEvent(event);
}

void SidebarChannelItem::leaveEvent(QEvent *event)
{
    m_hovered = false;
    update();
    QWidget::leaveEvent(event);
}

void SidebarChannelItem::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint()))
        emit activated(m_channel);
    QWidget::mouseReleaseEvent(event);
}
