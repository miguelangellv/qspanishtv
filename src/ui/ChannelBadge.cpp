#include "ui/ChannelBadge.h"

#include "ui/LogoCache.h"
#include "ui/Theme.h"

#include <QPainter>
#include <QUrl>

ChannelBadge::ChannelBadge(int size, QWidget *parent)
    : QWidget(parent)
    , m_size(size)
{
    setFixedSize(size, size);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);

    connect(&LogoCache::instance(), &LogoCache::loaded, this, [this](const QString &url) {
        if (m_channel.value(QStringLiteral("logoUrl")).toString() == url)
            update();
    });
}

void ChannelBadge::setChannel(const QVariantMap &channel)
{
    if (m_channel == channel)
        return;
    m_channel = channel;
    update();
}

void ChannelBadge::setShowImage(bool showImage)
{
    if (m_showImage == showImage)
        return;
    m_showImage = showImage;
    update();
}

void ChannelBadge::setBadgeSize(int size)
{
    if (m_size == size)
        return;
    m_size = size;
    setFixedSize(size, size);
    update();
}

void ChannelBadge::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    Theme::paintChannelBadge(painter, QRectF(rect()), m_channel, m_showImage);
}
