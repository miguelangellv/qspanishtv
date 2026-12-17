#include "AutonomicasPlugin.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QScopeGuard>

#include <utility>

AutonomicasPlugin::AutonomicasPlugin(QObject *parent)
    : QObject(parent)
{
    const auto addChannel = [this](const QString &id,
                                   const QString &streamUrl,
                                   const QString &name,
                                   const QString &shortName,
                                   const QString &category,
                                   const QString &color,
                                   const QString &description,
                                   const QString &website,
                                   int order) {
        LiveChannel channel;
        channel.id = id;
        channel.streamUrl = QUrl(streamUrl);
        channel.info.id = id;
        channel.info.name = name;
        channel.info.shortName = shortName;
        channel.info.category = category;
        channel.info.color = color;
        channel.info.textColor = QStringLiteral("#ffffff");
        channel.info.description = description;
        channel.info.website = website;
        channel.info.order = order;
        m_channels.append(channel);
    };

    addChannel(QStringLiteral("tv3"),
               QStringLiteral("https://directes3-tv-cat.3catdirectes.cat/"
                              "live-content/tv3-hls/master.m3u8"),
               QStringLiteral("TV3"),
               QStringLiteral("3"),
               QStringLiteral("Cataluña"),
               QStringLiteral("#d6001c"),
               QStringLiteral("La televisión pública catalana: informativos, series y "
                              "entretenimiento."),
               QStringLiteral("https://www.3cat.cat/3cat/directes/tv3/"),
               20);

    addChannel(QStringLiteral("324"),
               QStringLiteral("https://directes-tv-int.3catdirectes.cat/"
                              "live-origin/canal324-hls/master.m3u8"),
               QStringLiteral("3Cat Info"),
               QStringLiteral("324"),
               QStringLiteral("Cataluña"),
               QStringLiteral("#009ee0"),
               QStringLiteral("El canal de noticias de 3Cat, información las 24 horas."),
               QStringLiteral("https://www.3cat.cat/3cat/directes/324/"),
               21);

    addChannel(QStringLiteral("etb1"),
               QStringLiteral("https://cdn1.etbon.eus/etb1/index.m3u8"),
               QStringLiteral("ETB 1"),
               QStringLiteral("ETB1"),
               QStringLiteral("País Vasco"),
               QStringLiteral("#0067b1"),
               QStringLiteral("La primera cadena pública vasca, que emite en euskera."),
               QStringLiteral("https://www.eitb.eus/es/television/etb1/"),
               22);

    addChannel(QStringLiteral("etb2"),
               QStringLiteral("https://cdn1.etbon.eus/etb2/index.m3u8"),
               QStringLiteral("ETB 2"),
               QStringLiteral("ETB2"),
               QStringLiteral("País Vasco"),
               QStringLiteral("#00a651"),
               QStringLiteral("La segunda cadena pública vasca, que emite en castellano."),
               QStringLiteral("https://www.eitb.eus/es/television/etb2/"),
               23);

    addChannel(QStringLiteral("canalsur"),
               QStringLiteral("https://dfk2a268yviz9.cloudfront.net/v1/master/"
                              "3722c60a815c199d9c0ef36c5b73da68a62b09d1/"
                              "cc-ddiii1m6jt6of/CanalSurAndaluciaES.m3u8"),
               QStringLiteral("Canal Sur"),
               QStringLiteral("CS"),
               QStringLiteral("Andalucía"),
               QStringLiteral("#009540"),
               QStringLiteral("La televisión pública andaluza: informativos, cultura y "
                              "entretenimiento."),
               QStringLiteral("https://www.canalsur.es/"),
               24);

    addChannel(QStringLiteral("canalsur2"),
               QStringLiteral("https://cdnlive.codev8.net/rtvalive/smil:channel22.smil/"
                              "playlist.m3u8"),
               QStringLiteral("Canal Sur 2"),
               QStringLiteral("CS2"),
               QStringLiteral("Andalucía"),
               QStringLiteral("#00a99d"),
               QStringLiteral("La segunda cadena de Canal Sur, con contenidos "
                              "alternativos y deporte."),
               QStringLiteral("https://www.canalsur.es/"),
               25);

    // Telemadrid publica una URL firmada de larga duración. Si la cadena la
    // renueva, basta con actualizar esta entrada del plugin.
    addChannel(QStringLiteral("telemadrid"),
               QStringLiteral("https://live.telemadrid.cross-media.es/6389770581112/"
                              "eu-central-1/6416060453001/"
                              "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9."
                              "eyJob3N0IjoiajI5YjgyLmVncmVzcy5haGc3NmwiLCJhY2NvdW50X2lkIjoiNjQxNjA2MDQ1MzAwMSIsImVobiI6ImxpdmUudGVsZW1hZHJpZC5jcm9zcy1tZWRpYS5lcyIsImlzcyI6ImJsaXZlLXBsYXliYWNrLXNvdXJjZS1hcGkiLCJzdWIiOiJwYXRobWFwdG9rZW4iLCJhdWQiOlsiNjQxNjA2MDQ1MzAwMSJdLCJqdGkiOiI2Mzg5NzcwNTgxMTEyIn0."
                              "kqriAMUkHT6m0V6wkCHJum_EUyL4PAi1zJMKlfmYHEU/"
                              "playlist-hls.m3u8"),
               QStringLiteral("Telemadrid"),
               QStringLiteral("TM"),
               QStringLiteral("Madrid"),
               QStringLiteral("#0c4da2"),
               QStringLiteral("La televisión pública de la Comunidad de Madrid."),
               QStringLiteral("https://www.telemadrid.es/directo/"),
               26);

    // CMMPlay publica un HLS firmado con una validez de pocas horas, así que
    // la URL se resuelve en cada reproducción (ver resolveCmm()).
    addChannel(QStringLiteral("cmm"),
               QString(),
               QStringLiteral("CMM TV"),
               QStringLiteral("CMM"),
               QStringLiteral("Castilla-La Mancha"),
               QStringLiteral("#c8102e"),
               QStringLiteral("La televisión pública de Castilla-La Mancha."),
               QStringLiteral("https://www.cmmedia.es/en-directo/tv/"),
               27);
}

QString AutonomicasPlugin::pluginId() const
{
    return QStringLiteral("autonomicas");
}

QString AutonomicasPlugin::pluginName() const
{
    return QStringLiteral("Autonómicas");
}

QString AutonomicasPlugin::pluginVersion() const
{
    return QStringLiteral("1.0.0");
}

QString AutonomicasPlugin::pluginDescription() const
{
    return QStringLiteral("Televisiones públicas autonómicas: TV3, 3Cat Info, "
                          "ETB 1, ETB 2, Canal Sur, Canal Sur 2, Telemadrid y CMM TV.");
}

QList<ChannelInfo> AutonomicasPlugin::channels() const
{
    QList<ChannelInfo> result;
    result.reserve(m_channels.size());
    for (const LiveChannel &channel : m_channels)
        result.append(channel.info);
    return result;
}

const AutonomicasPlugin::LiveChannel *AutonomicasPlugin::findChannel(const QString &id) const
{
    for (const LiveChannel &channel : m_channels) {
        if (channel.id == id)
            return &channel;
    }
    return nullptr;
}

void AutonomicasPlugin::resolveStream(
    const QString &channelId,
    QNetworkAccessManager *network,
    std::function<void(const QVariantMap &stream)> onSuccess,
    std::function<void(const QString &error)> onError)
{
    const LiveChannel *channel = findChannel(channelId);
    if (!channel) {
        onError(QStringLiteral("Autonómicas: canal desconocido «%1».").arg(channelId));
        return;
    }

    if (!channel->streamUrl.isValid()) {
        resolveCmm(network, channel, std::move(onSuccess), std::move(onError));
        return;
    }

    QVariantMap result;
    result.insert(QStringLiteral("url"), channel->streamUrl.toString());
    result.insert(QStringLiteral("mimeType"),
                  QStringLiteral("application/vnd.apple.mpegurl"));
    result.insert(QStringLiteral("title"), channel->info.name);
    result.insert(QStringLiteral("channelName"), channel->info.name);
    result.insert(QStringLiteral("live"), true);
    onSuccess(result);
}

namespace {
constexpr auto kUserAgent =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) "
    "Chrome/131.0 Safari/537.36";
constexpr auto kCmmLivePage = "https://www.cmmplay.es/live/469/Television";
constexpr auto kCmmError =
    "CMM: no se pudo obtener el directo de CMMPlay. Inténtalo de nuevo.";
} // namespace

void AutonomicasPlugin::resolveCmm(
    QNetworkAccessManager *network,
    const LiveChannel *channel,
    std::function<void(const QVariantMap &stream)> onSuccess,
    std::function<void(const QString &error)> onError)
{
    if (!network) {
        onError(QString::fromLatin1(kCmmError));
        return;
    }

    const auto fail = [onError](const QString &message) {
        if (onError)
            onError(message);
    };

    QNetworkRequest pageRequest{QUrl(QString::fromLatin1(kCmmLivePage))};
    pageRequest.setRawHeader("User-Agent", kUserAgent);
    pageRequest.setRawHeader("Accept", "text/html,application/xhtml+xml");
    pageRequest.setRawHeader("Accept-Language", "es-ES,es;q=0.9");
    pageRequest.setTransferTimeout(10000);

    QNetworkReply *pageReply = network->get(pageRequest);
    m_pending.insert(pageReply);

    connect(pageReply, &QNetworkReply::finished, this,
            [this, pageReply, network, channel,
             onSuccess = std::move(onSuccess), fail]() mutable {
        m_pending.remove(pageReply);
        const auto cleanup = qScopeGuard([pageReply] { pageReply->deleteLater(); });

        if (pageReply->error() == QNetworkReply::OperationCanceledError)
            return;

        if (pageReply->error() != QNetworkReply::NoError) {
            fail(QString::fromLatin1(kCmmError));
            return;
        }

        // La página incluye un iframe del reproductor de Mangomolo. Su firma
        // cambia en cada carga, así que hay que pedir el iframe y leer de ahí
        // la URL del HLS.
        const QString html = QString::fromUtf8(pageReply->readAll());
        static const QRegularExpression playerPattern(
            QStringLiteral("//player\\.mangomolo\\.com/v1/live[^\"'\\s<>]*"));
        const QRegularExpressionMatch playerMatch = playerPattern.match(html);
        if (!playerMatch.hasMatch()) {
            fail(QString::fromLatin1(kCmmError));
            return;
        }

        QString playerUrl = playerMatch.captured(0);
        playerUrl.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
        if (playerUrl.startsWith(QStringLiteral("//")))
            playerUrl.prepend(QStringLiteral("https:"));

        QNetworkRequest playerRequest{QUrl(playerUrl)};
        playerRequest.setRawHeader("User-Agent", kUserAgent);
        playerRequest.setRawHeader("Accept", "text/html,application/javascript");
        playerRequest.setRawHeader("Accept-Language", "es-ES,es;q=0.9");
        playerRequest.setTransferTimeout(10000);

        QNetworkReply *playerReply = network->get(playerRequest);
        m_pending.insert(playerReply);

        connect(playerReply, &QNetworkReply::finished, this,
                [this, playerReply, channel,
                 onSuccess = std::move(onSuccess),
                 fail]() {
            m_pending.remove(playerReply);
            const auto playerCleanup =
                qScopeGuard([playerReply] { playerReply->deleteLater(); });

            if (playerReply->error() == QNetworkReply::OperationCanceledError)
                return;

            if (playerReply->error() != QNetworkReply::NoError) {
                fail(QString::fromLatin1(kCmmError));
                return;
            }

            const QString playerHtml = QString::fromUtf8(playerReply->readAll());
            static const QRegularExpression streamPattern(
                QStringLiteral("https?://[^\"'\\s<>]+\\.m3u8[^\"'\\s<>]*"));
            const QRegularExpressionMatch streamMatch = streamPattern.match(playerHtml);
            if (!streamMatch.hasMatch()) {
                fail(QString::fromLatin1(kCmmError));
                return;
            }

            QVariantMap result;
            result.insert(QStringLiteral("url"), streamMatch.captured(0));
            result.insert(QStringLiteral("mimeType"),
                          QStringLiteral("application/vnd.apple.mpegurl"));
            result.insert(QStringLiteral("title"), channel->info.name);
            result.insert(QStringLiteral("channelName"), channel->info.name);
            result.insert(QStringLiteral("live"), true);

            if (onSuccess)
                onSuccess(result);
        });
    });
}

void AutonomicasPlugin::cancelPendingRequests()
{
    const auto replies = m_pending;
    m_pending.clear();
    for (QNetworkReply *reply : replies) {
        if (reply)
            reply->abort();
    }
}
