#include "ui/ChannelCard.h"

#include "ui/LogoCache.h"
#include "ui/Theme.h"

#include <QFontMetrics>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

ChannelCard::ChannelCard(const QVariantMap &channel, QWidget *parent)
    : QWidget(parent)
    , m_channel(channel)
{
    setCursor(Qt::PointingHandCursor);
    setMinimumWidth(230);

    connect(&LogoCache::instance(), &LogoCache::loaded, this, [this](const QString &url) {
        if (m_channel.value(QStringLiteral("logoUrl")).toString() == url)
            update();
    });
}

void ChannelCard::setFeatured(bool featured)
{
    if (m_featured == featured)
        return;
    m_featured = featured;
    updateGeometry();
    update();
}

void ChannelCard::setCardWidth(int width)
{
    setFixedWidth(width);
    update();
}

QSize ChannelCard::sizeHint() const
{
    return {width() > 0 ? width() : 270, m_featured ? 300 : 246};
}

void ChannelCard::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QColor channelColor = Theme::channelColor(m_channel);
    const int artworkHeight = m_featured ? 188 : 142;
    const QRectF card = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

    QPainterPath cardPath;
    cardPath.addRoundedRect(card, Theme::Radius, Theme::Radius);

    painter.save();
    painter.setClipPath(cardPath);

    painter.fillPath(cardPath, Theme::Surface);

    QLinearGradient gradient(0, 0, 0, artworkHeight);
    gradient.setColorAt(0.0, channelColor.darker(120));
    gradient.setColorAt(0.55, channelColor.darker(230));
    gradient.setColorAt(1.0, Theme::Surface);
    painter.fillRect(QRectF(0, 0, width(), artworkHeight), gradient);

    const int badgeSize = m_featured ? 60 : 48;
    Theme::paintChannelBadge(painter, QRectF(16, 14, badgeSize, badgeSize), m_channel);

    // Insignia EN DIRECTO.
    const QFont liveFont = Theme::font(9, QFont::DemiBold);
    painter.setFont(liveFont);
    const QFontMetrics liveMetrics(liveFont);
    const int liveWidth = liveMetrics.horizontalAdvance(QStringLiteral("EN DIRECTO")) + 36;
    const QRectF livePill(width() - 12 - liveWidth, 12, liveWidth, 22);
    painter.setBrush(Theme::alpha(Qt::black, 0.35));
    painter.setPen(QPen(Theme::alpha(Qt::white, 0.18), 1.0));
    painter.drawRoundedRect(livePill, Theme::RadiusSmall, Theme::RadiusSmall);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Theme::Green);
    painter.drawEllipse(QPointF(livePill.left() + 12, livePill.center().y()), 3, 3);
    painter.setPen(Qt::white);
    painter.drawText(QRectF(livePill.left() + 19, livePill.top(), liveWidth - 26, livePill.height()),
                     Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("EN DIRECTO"));

    if (m_hovered) {
        const QPointF center(width() / 2.0, artworkHeight / 2.0);
        painter.setBrush(Theme::alpha(Theme::Bg, 0.82));
        painter.setPen(QPen(Theme::alpha(Qt::white, 0.3), 1.0));
        painter.drawEllipse(center, 22, 22);
        const QPixmap icon = Theme::iconPixmap(QStringLiteral("play"), Qt::white, 19,
                                               devicePixelRatioF());
        if (!icon.isNull())
            painter.drawPixmap(QRectF(center.x() - 9.5, center.y() - 9.5, 19, 19), icon,
                               QRectF(icon.rect()));
    }

    const QString name = m_channel.value(QStringLiteral("name")).toString();
    const QString category = m_channel.value(QStringLiteral("category")).toString();
    const QString plugin = m_channel.value(QStringLiteral("pluginName")).toString();

    const QFont titleFont = Theme::displayFont(m_featured ? 20 : 16, QFont::DemiBold);
    painter.setFont(titleFont);
    painter.setPen(Theme::Text);
    const int textX = 16;
    const int textWidth = width() - textX * 2;
    painter.drawText(QRect(textX, artworkHeight + 13, textWidth, m_featured ? 28 : 22),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     QFontMetrics(titleFont).elidedText(name, Qt::ElideRight, textWidth));

    const QFont metaFont = Theme::font(10);
    painter.setFont(metaFont);
    painter.setPen(Theme::Muted);
    const int metaY = artworkHeight + 13 + (m_featured ? 30 : 22) + 3;
    painter.drawText(QRect(textX, metaY, textWidth, 16),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     QFontMetrics(metaFont).elidedText(category + QStringLiteral("  ·  ") + plugin,
                                                       Qt::ElideRight, textWidth));

    if (m_featured) {
        const QString description = m_channel.value(QStringLiteral("description")).toString();
        if (!description.isEmpty()) {
            const QFont descriptionFont = Theme::font(11);
            painter.setFont(descriptionFont);
            painter.setPen(Theme::TextSecondary);
            painter.drawText(QRect(textX, metaY + 19, textWidth, 32),
                             Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                             QFontMetrics(descriptionFont).elidedText(description, Qt::ElideRight,
                                                                      textWidth * 2));
        }
    }

    painter.restore();

    painter.setPen(QPen(m_hovered ? Theme::Accent : Theme::BorderSoft, 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(cardPath);
}

void ChannelCard::enterEvent(QEnterEvent *event)
{
    m_hovered = true;
    update();
    QWidget::enterEvent(event);
}

void ChannelCard::leaveEvent(QEvent *event)
{
    m_hovered = false;
    update();
    QWidget::leaveEvent(event);
}

void ChannelCard::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint()))
        emit activated(m_channel);
    QWidget::mouseReleaseEvent(event);
}
