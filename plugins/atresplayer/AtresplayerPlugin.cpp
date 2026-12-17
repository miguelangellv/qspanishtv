#include "AtresplayerPlugin.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScopeGuard>
#include <QUrl>

#include <chrono>
#include <utility>

namespace {
constexpr auto kApiBase = "https://api.atresplayer.com/player/v1/live/";
constexpr auto kUserAgent =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) "
    "Chrome/131.0.0.0 Safari/537.36";

int sourcePriority(const QString &type)
{
    if (type == QStringLiteral("application/vnd.apple.mpegurl"))
        return 0;
    if (type == QStringLiteral("application/hls+legacy"))
        return 1;
    if (type == QStringLiteral("application/hls+legacyv3"))
        return 2;
    if (type == QStringLiteral("application/dash+xml"))
        return 3;
    if (type == QStringLiteral("application/hls+4K"))
        return 4;
    // Las variantes SSAI insertan publicidad; se usan solo como último recurso.
    if (type == QStringLiteral("application/hls+ssai"))
        return 10;
    if (type == QStringLiteral("application/dash+ssai"))
        return 11;
    return 20;
}

QUrl absoluteUrl(const QString &source)
{
    if (source.trimmed().isEmpty())
        return {};
    if (source.startsWith(QStringLiteral("//")))
        return QUrl(QStringLiteral("https:") + source);
    return QUrl(source);
}
} // namespace

AtresplayerPlugin::AtresplayerPlugin(QObject *parent)
    : QObject(parent)
{
    const auto addChannel = [this](const QString &id,
                                   const QString &pageId,
                                   const QString &name,
                                   const QString &shortName,
                                   const QString &category,
                                   const QString &color,
                                   const QString &description,
                                   const QString &website,
                                   int order) {
        LiveChannel channel;
        channel.id = id;
        channel.pageId = pageId;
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

    addChannel(QStringLiteral("antena3"),
               QStringLiteral("5a6a165a7ed1a834493ebf6a"),
               QStringLiteral("Antena 3"),
               QStringLiteral("A3"),
               QStringLiteral("Generalista"),
               QStringLiteral("#ff5a36"),
               QStringLiteral("La cadena generalista de Atresmedia: informativos, "
                              "entretenimiento, series y deporte en directo."),
               QStringLiteral("https://www.atresplayer.com/directos/antena3/"),
               0);

    addChannel(QStringLiteral("lasexta"),
               QStringLiteral("5a6a172c7ed1a834493ebf6b"),
               QStringLiteral("laSexta"),
               QStringLiteral("l6"),
               QStringLiteral("Generalista"),
               QStringLiteral("#00a651"),
               QStringLiteral("Actualidad, humor y deporte en el directo de laSexta."),
               QStringLiteral("https://www.atresplayer.com/directos/lasexta/"),
               1);

    addChannel(QStringLiteral("neox"),
               QStringLiteral("5a6a17da7ed1a834493ebf6d"),
               QStringLiteral("Neox"),
               QStringLiteral("NX"),
               QStringLiteral("Entretenimiento"),
               QStringLiteral("#8e44ad"),
               QStringLiteral("Series, animación y cine para todos los públicos."),
               QStringLiteral("https://www.atresplayer.com/directos/neox/"),
               2);

    addChannel(QStringLiteral("nova"),
               QStringLiteral("5a6a180b7ed1a834493ebf6e"),
               QStringLiteral("Nova"),
               QStringLiteral("NV"),
               QStringLiteral("Entretenimiento"),
               QStringLiteral("#00aeef"),
               QStringLiteral("Telenovelas, magazines y programas de corazón."),
               QStringLiteral("https://www.atresplayer.com/directos/nova/"),
               3);

    addChannel(QStringLiteral("mega"),
               QStringLiteral("5a6a18357ed1a834493ebf6f"),
               QStringLiteral("Mega"),
               QStringLiteral("MG"),
               QStringLiteral("Documentales"),
               QStringLiteral("#e30613"),
               QStringLiteral("Documentales, historia y divulgación en directo."),
               QStringLiteral("https://www.atresplayer.com/directos/mega/"),
               4);

    addChannel(QStringLiteral("atreseries"),
               QStringLiteral("5a6a189a7ed1a834493ebf70"),
               QStringLiteral("Atreseries"),
               QStringLiteral("AS"),
               QStringLiteral("Series"),
               QStringLiteral("#f4a300"),
               QStringLiteral("Series españolas e internacionales, sin interrupciones."),
               QStringLiteral("https://www.atresplayer.com/directos/atreseries/"),
               5);
}

QString AtresplayerPlugin::pluginId() const
{
    return QStringLiteral("atresplayer");
}

QString AtresplayerPlugin::pluginName() const
{
    return QStringLiteral("Atresplayer");
}

QString AtresplayerPlugin::pluginVersion() const
{
    return QStringLiteral("1.0.0");
}

QString AtresplayerPlugin::pluginDescription() const
{
    return QStringLiteral("Canales en directo de Atresmedia: Antena 3, laSexta, "
                          "Neox, Nova, Mega y Atreseries.");
}

QList<ChannelInfo> AtresplayerPlugin::channels() const
{
    QList<ChannelInfo> result;
    result.reserve(m_channels.size());
    for (const LiveChannel &channel : m_channels)
        result.append(channel.info);
    return result;
}

const AtresplayerPlugin::LiveChannel *AtresplayerPlugin::findChannel(const QString &id) const
{
    for (const LiveChannel &channel : m_channels) {
        if (channel.id == id)
            return &channel;
    }
    return nullptr;
}

void AtresplayerPlugin::resolveStream(
    const QString &channelId,
    QNetworkAccessManager *network,
    std::function<void(const QVariantMap &stream)> onSuccess,
    std::function<void(const QString &error)> onError)
{
    const LiveChannel *channel = findChannel(channelId);
    if (!channel) {
        onError(QStringLiteral("Atresplayer: canal desconocido «%1».").arg(channelId));
        return;
    }

    const QUrl apiUrl(QString::fromLatin1(kApiBase) + channel->pageId);
    QNetworkRequest request(apiUrl);
    request.setRawHeader("User-Agent", kUserAgent);
    request.setRawHeader("Accept", "application/json, text/plain, */*");
    request.setRawHeader("Accept-Language", "es-ES,es;q=0.9,en;q=0.7");
    request.setRawHeader("Referer", "https://www.atresplayer.com/");
    request.setRawHeader("Origin", "https://www.atresplayer.com");
    request.setTransferTimeout(15000);

    QNetworkReply *reply = network->get(request);
    m_pending.insert(reply);

    connect(reply, &QNetworkReply::finished, this,
            [this, reply, channelName = channel->info.name,
             onSuccess = std::move(onSuccess), onError = std::move(onError)] {
        m_pending.remove(reply);
        const auto cleanup = qScopeGuard([reply] { reply->deleteLater(); });

        if (reply->error() == QNetworkReply::OperationCanceledError)
            return;

        if (reply->error() != QNetworkReply::NoError) {
            onError(QStringLiteral("No se pudo conectar con Atresplayer: %1")
                        .arg(reply->errorString()));
            return;
        }

        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status != 200) {
            onError(QStringLiteral("Atresplayer respondió con HTTP %1.").arg(status));
            return;
        }

        const QByteArray body = reply->readAll();
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
            onError(QStringLiteral("Atresplayer devolvió una respuesta no válida."));
            return;
        }

        const QJsonObject root = document.object();
        QJsonArray sources = root.value(QStringLiteral("sourcesLive")).toArray();
        if (sources.isEmpty())
            sources = root.value(QStringLiteral("sources")).toArray();

        struct Candidate
        {
            QUrl url;
            QString type;
            int priority = 99;
        };

        Candidate best;
        for (const QJsonValue &value : std::as_const(sources)) {
            const QJsonObject source = value.toObject();
            const QString type = source.value(QStringLiteral("type")).toString();
            const QUrl url = absoluteUrl(source.value(QStringLiteral("src")).toString());
            if (!url.isValid() || url.isEmpty())
                continue;

            const int priority = sourcePriority(type);
            if (best.url.isEmpty() || priority < best.priority) {
                best.url = url;
                best.type = type;
                best.priority = priority;
            }
        }

        if (best.url.isEmpty()) {
            const QString apiError = root.value(QStringLiteral("error_description")).toString();
            onError(apiError.isEmpty()
                        ? QStringLiteral("Atresplayer no devolvió ninguna señal para %1.")
                              .arg(channelName)
                        : QStringLiteral("Atresplayer: %1").arg(apiError));
            return;
        }

        QVariantMap result;
        result.insert(QStringLiteral("url"), best.url.toString());
        result.insert(QStringLiteral("mimeType"), best.type);
        result.insert(QStringLiteral("title"),
                      root.value(QStringLiteral("titulo")).toString(channelName));

        QString poster = root.value(QStringLiteral("imgPoster")).toString();
        // Atresplayer devuelve a veces la carpeta del recorte; el nombre del
        // archivo se construye con el tamaño deseado.
        if (poster.endsWith(QLatin1Char('/')))
            poster += QStringLiteral("1440x810.jpg");
        result.insert(QStringLiteral("poster"), poster);
        result.insert(QStringLiteral("channelName"), channelName);
        result.insert(QStringLiteral("live"), true);
        // Las variantes de Atresplayer incluyen audio y vídeo en los mismos
        // segmentos, aunque la lista maestra también anuncie pistas de audio.
        result.insert(QStringLiteral("variantsAreMuxed"), true);
        result.insert(QStringLiteral("headers"), QVariantMap{
            {QStringLiteral("User-Agent"), QString::fromLatin1(kUserAgent)},
            {QStringLiteral("Referer"), QStringLiteral("https://www.atresplayer.com/")},
        });
        onSuccess(result);
    });
}

void AtresplayerPlugin::cancelPendingRequests()
{
    const auto replies = m_pending;
    m_pending.clear();
    for (QNetworkReply *reply : replies) {
        if (reply)
            reply->abort();
    }
}
