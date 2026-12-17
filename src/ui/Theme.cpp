#include "ui/Theme.h"

#include "ui/LogoCache.h"

#include <QFile>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>

namespace Theme {
namespace {
constexpr auto kIconRoot = ":/assets/icons/";

QPixmap renderIcon(const QString &name, const QColor &color, int size, qreal dpr)
{
    QFile file(QString::fromLatin1(kIconRoot) + name + QStringLiteral(".svg"));
    if (!file.open(QIODevice::ReadOnly))
        return {};

    QSvgRenderer renderer(file.readAll());
    if (!renderer.isValid())
        return {};

    const int pixels = qMax(1, qRound(size * dpr));
    QImage image(pixels, pixels, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    renderer.render(&painter, QRectF(0, 0, pixels, pixels));
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(image.rect(), color);
    painter.end();

    QPixmap pixmap = QPixmap::fromImage(image);
    pixmap.setDevicePixelRatio(dpr);
    return pixmap;
}
} // namespace

QColor alpha(const QColor &color, qreal opacityWanted)
{
    QColor result = color;
    result.setAlphaF(qBound<qreal>(0.0, opacityWanted, 1.0));
    return result;
}

QFont font(int pixelSize, int weight)
{
    // La familia tipográfica la decide KDE (Noto Sans por defecto). Se usa la
    // misma fuente del escritorio para que la app no parezca un mundo aparte.
    static const QString family = [] {
        const QString system = QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
        if (!system.isEmpty())
            return system;
        const QStringList families = QFontDatabase::families();
        for (const char *candidate : {"Noto Sans", "Inter", "DejaVu Sans"}) {
            if (families.contains(QLatin1String(candidate)))
                return QString::fromLatin1(candidate);
        }
        return QStringLiteral("sans-serif");
    }();

    QFont result(family);
    result.setPixelSize(pixelSize);
    result.setWeight(static_cast<QFont::Weight>(weight));
    return result;
}

QFont displayFont(int pixelSize, int weight)
{
    return font(pixelSize, weight);
}

QPixmap iconPixmap(const QString &name, const QColor &color, int size, qreal devicePixelRatio)
{
    static QHash<QString, QPixmap> cache;
    const qreal dpr = qMax<qreal>(1.0, devicePixelRatio);
    const QString key = name + QLatin1Char('|') + color.name(QColor::HexArgb)
        + QLatin1Char('|') + QString::number(size) + QLatin1Char('|')
        + QString::number(dpr, 'f', 2);

    const auto found = cache.constFind(key);
    if (found != cache.constEnd())
        return *found;

    QPixmap pixmap = renderIcon(name, color, size, dpr);
    cache.insert(key, pixmap);
    return pixmap;
}

QString formatCount(int count, const QString &singular, const QString &plural)
{
    return QString::number(count) + QLatin1Char(' ') + (count == 1 ? singular : plural);
}

QColor channelColor(const QVariantMap &channel)
{
    const QColor color(channel.value(QStringLiteral("color")).toString());
    return color.isValid() ? color : Accent;
}

void paintChannelBadge(QPainter &painter, const QRectF &rect, const QVariantMap &channel,
                       bool showImage)
{
    const QColor color = channelColor(channel);
    const QString shortName = channel.value(QStringLiteral("shortName")).toString();
    const QUrl logoUrl(channel.value(QStringLiteral("logoUrl")).toString());

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    QPainterPath path;
    const qreal badgeRadius = qMin<qreal>(8.0, rect.width() * 0.2);
    path.addRoundedRect(rect, badgeRadius, badgeRadius);
    painter.fillPath(path, color);
    painter.setClipPath(path);

    bool paintedLogo = false;
    if (showImage && logoUrl.isValid()) {
        QPixmap logo = LogoCache::instance().pixmap(logoUrl);
        if (logo.isNull()) {
            LogoCache::instance().request(logoUrl);
        } else {
            const qreal margin = rect.width() * 0.12;
            const QRectF target = rect.adjusted(margin, margin, -margin, -margin);
            const QSizeF scaled = QSizeF(logo.size()).scaled(target.size(), Qt::KeepAspectRatio);
            const QRectF destination(target.center().x() - scaled.width() / 2.0,
                                     target.center().y() - scaled.height() / 2.0,
                                     scaled.width(), scaled.height());
            painter.drawPixmap(destination, logo, QRectF(logo.rect()));
            paintedLogo = true;
        }
    }

    if (!paintedLogo) {
        const QString text = shortName.isEmpty() ? QStringLiteral("TV") : shortName;
        QFont badgeFont = font(qMax(11, qRound(rect.width()
                                               * (text.size() > 2 ? 0.27 : 0.34))),
                               QFont::Bold);
        painter.setFont(badgeFont);
        const QColor textColor(channel.value(QStringLiteral("textColor"))
                                   .toString());
        painter.setPen(textColor.isValid() ? textColor : QColor(Qt::white));
        painter.drawText(rect, Qt::AlignCenter, text);
    }

    painter.restore();
}

} // namespace Theme
