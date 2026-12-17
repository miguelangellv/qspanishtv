#include "RtvePlugin.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScopeGuard>
#include <QUrl>

#include <utility>

namespace {
constexpr auto kApiBase = "https://www.rtve.es/api/lives/directos/";
constexpr auto kStreamBase = "https://rtvelivestream.rtve.es/rtvesec/";
constexpr auto kUserAgent =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) "
    "Chrome/131.0.0.0 Safari/537.36";

QUrl liveStream(const QString &path)
{
    return QUrl(QString::fromLatin1(kStreamBase) + path);
}
} // namespace

RtvePlugin::RtvePlugin(QObject *parent)
    : QObject(parent)
{
    const auto addChannel = [this](const QString &id,
                                   const QString &permalink,
                                   const QString &streamPath,
                                   const QString &name,
                                   const QString &shortName,
                                   const QString &category,
                                   const QString &color,
                                   const QString &description,
                                   const QString &website,
                                   int order) {
        LiveChannel channel;
        channel.id = id;
        channel.permalink = permalink;
        channel.streamUrl = liveStream(streamPath);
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

    addChannel(QStringLiteral("la1"),
               QStringLiteral("la-1"),
               QStringLiteral("la1/la1_main.m3u8"),
               QStringLiteral("La 1"),
               QStringLiteral("L1"),
               QStringLiteral("Generalista"),
               QStringLiteral("#1554a8"),
               QStringLiteral("La primera cadena de Televisión Española: informativos, "
                              "series, cine y entretenimiento."),
               QStringLiteral("https://www.rtve.es/directo/la-1/"),
               10);

    addChannel(QStringLiteral("la2"),
               QStringLiteral("la-2"),
               QStringLiteral("la2/la2_main.m3u8"),
               QStringLiteral("La 2"),
               QStringLiteral("L2"),
               QStringLiteral("Cultural"),
               QStringLiteral("#008d8d"),
               QStringLiteral("Documentales, cultura, música y programas divulgativos "
                              "de Televisión Española."),
               QStringLiteral("https://www.rtve.es/directo/la-2/"),
               11);

    addChannel(QStringLiteral("24h"),
               QStringLiteral("24h"),
               QStringLiteral("24h/24h_main.m3u8"),
               QStringLiteral("24 Horas"),
               QStringLiteral("24h"),
               QStringLiteral("Informativos"),
               QStringLiteral("#1f3b73"),
               QStringLiteral("El canal de noticias de RTVE, informativos las 24 horas."),
               QStringLiteral("https://www.rtve.es/directo/canal-24h/"),
               12);

    addChannel(QStringLiteral("tdp"),
               QStringLiteral("tdp"),
               QStringLiteral("tdp/tdp_main.m3u8"),
               QStringLiteral("Teledeporte"),
               QStringLiteral("TDP"),
               QStringLiteral("Deportes"),
               QStringLiteral("#e2001a"),
               QStringLiteral("El canal de deportes de RTVE: directos y grandes eventos."),
               QStringLiteral("https://www.rtve.es/directo/teledeporte/"),
               13);

    addChannel(QStringLiteral("clan"),
               QStringLiteral("clan"),
               QStringLiteral("clan/clan_main.m3u8"),
               QStringLiteral("Clan"),
               QStringLiteral("CL"),
               QStringLiteral("Infantil"),
               QStringLiteral("#f39200"),
               QStringLiteral("Series y programas infantiles para los más pequeños."),
               QStringLiteral("https://www.rtve.es/play/clan/directo/"),
               14);
}

QString RtvePlugin::pluginId() const
{
    return QStringLiteral("rtve");
}

QString RtvePlugin::pluginName() const
{
    return QStringLiteral("RTVE");
}

QString RtvePlugin::pluginVersion() const
{
    return QStringLiteral("1.0.0");
}

QString RtvePlugin::pluginDescription() const
{
    return QStringLiteral("Directos de RTVE: La 1, La 2, 24 Horas, Teledeporte y Clan.");
}

QList<ChannelInfo> RtvePlugin::channels() const
{
    QList<ChannelInfo> result;
    result.reserve(m_channels.size());
    for (const LiveChannel &channel : m_channels)
        result.append(channel.info);
    return result;
}

const RtvePlugin::LiveChannel *RtvePlugin::findChannel(const QString &id) const
{
    for (const LiveChannel &channel : m_channels) {
        if (channel.id == id)
            return &channel;
    }
    return nullptr;
}

void RtvePlugin::resolveStream(
    const QString &channelId,
    QNetworkAccessManager *network,
    std::function<void(const QVariantMap &stream)> onSuccess,
    std::function<void(const QString &error)> onError)
{
    const LiveChannel *channel = findChannel(channelId);
    if (!channel) {
        onError(QStringLiteral("RTVE: canal desconocido «%1».").arg(channelId));
        return;
    }

    const QUrl apiUrl(QString::fromLatin1(kApiBase) + channel->permalink
                      + QStringLiteral(".json"));
    QNetworkRequest request(apiUrl);
    request.setRawHeader("User-Agent", kUserAgent);
    request.setRawHeader("Accept", "application/json, text/plain, */*");
    request.setRawHeader("Accept-Language", "es-ES,es;q=0.9");
    request.setTransferTimeout(8000);

    QNetworkReply *reply = network->get(request);
    m_pending.insert(reply);

    connect(reply, &QNetworkReply::finished, this,
            [this, reply, streamUrl = channel->streamUrl,
             channelName = channel->info.name,
             onSuccess = std::move(onSuccess)] {
        m_pending.remove(reply);
        const auto cleanup = qScopeGuard([reply] { reply->deleteLater(); });

        if (reply->error() == QNetworkReply::OperationCanceledError)
            return;

        QVariantMap result;
        result.insert(QStringLiteral("url"), streamUrl.toString());
        result.insert(QStringLiteral("mimeType"),
                      QStringLiteral("application/vnd.apple.mpegurl"));
        result.insert(QStringLiteral("title"), channelName);

        // La API solo aporta el programa en emisión y una imagen de portada.
        // Aunque falle, la URL del directo sigue siendo válida.
        if (reply->error() == QNetworkReply::NoError) {
            const int status =
                reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (status == 200) {
                const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
                if (document.isObject()) {
                    const QJsonArray items =
                        document.object().value(QStringLiteral("page")).toObject()
                            .value(QStringLiteral("items")).toArray();
                    if (!items.isEmpty()) {
                        const QJsonObject item = items.at(0).toObject();
                        const QJsonObject now = item.value(QStringLiteral("now")).toObject();

                        QString title = now.value(QStringLiteral("titulo")).toString();
                        if (title.isEmpty())
                            title = item.value(QStringLiteral("titulo")).toString();
                        if (!title.isEmpty())
                            result.insert(QStringLiteral("title"), title);

                        QString poster = item.value(QStringLiteral("imagen")).toString();
                        if (poster.isEmpty())
                            poster = item.value(QStringLiteral("thumb")).toString();
                        if (!poster.isEmpty())
                            result.insert(QStringLiteral("poster"), poster);
                    }
                }
            }
        }

        result.insert(QStringLiteral("channelName"), channelName);
        result.insert(QStringLiteral("live"), true);
        onSuccess(result);
    });
}

void RtvePlugin::cancelPendingRequests()
{
    const auto replies = m_pending;
    m_pending.clear();
    for (QNetworkReply *reply : replies) {
        if (reply)
            reply->abort();
    }
}
