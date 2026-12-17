#include "plugins/PluginManager.h"
#include "plugins/HlsPlaylist.h"

#include <QDebug>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QJsonObject>
#include <QLibrary>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPluginLoader>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QTimer>
#include <QUuid>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace {
constexpr auto kPluginIid = QSPANISHTV_CHANNEL_PLUGIN_IID;

QString normalizedDirectory(const QString &path)
{
    if (path.trimmed().isEmpty())
        return {};
    return QDir::cleanPath(QDir(path).absolutePath());
}

// Reutiliza las cabeceras del plugin (User-Agent, Referer...) para que el
// servidor no rechace la lista ni los segmentos que se piden para medir.
void applyStreamHeaders(QNetworkRequest &request, const QVariantMap &stream)
{
    const QVariantMap headers = stream.value(QStringLiteral("headers")).toMap();
    for (auto it = headers.cbegin(); it != headers.cend(); ++it) {
        request.setRawHeader(it.key().toLatin1(), it.value().toString().toLatin1());
    }
    if (!headers.contains(QStringLiteral("User-Agent"))) {
        request.setRawHeader("User-Agent",
                             "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
                             "(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36");
    }
}
} // namespace

PluginManager::PluginManager(QObject *parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
    , m_watcher(new QFileSystemWatcher(this))
    , m_reloadTimer(new QTimer(this))
{
    m_network->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);

    m_reloadTimer->setSingleShot(true);
    m_reloadTimer->setInterval(750);
    connect(m_reloadTimer, &QTimer::timeout, this, [this] {
        if (!m_reloading)
            reloadPlugins();
    });

    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &) {
        // Un plugin nuevo puede estar copiándose; esperamos a que termine.
        m_reloadTimer->start();
    });

    discoverPluginDirectories();
    loadPlugins();
}

PluginManager::~PluginManager()
{
    unloadPlugins();
}

QString PluginManager::userPluginDirectory() const
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (base.isEmpty())
        base = QDir::homePath() + QStringLiteral("/.local/share");
    return QDir::cleanPath(base + QStringLiteral("/qspanishtv/plugins"));
}

void PluginManager::discoverPluginDirectories()
{
    QStringList dirs;
    const auto add = [&dirs](const QString &path) {
        const QString normalized = normalizedDirectory(path);
        if (!normalized.isEmpty() && !dirs.contains(normalized))
            dirs.append(normalized);
    };

    const QString env = qEnvironmentVariable("QSPANISHTV_PLUGIN_PATH");
    for (const QString &path : env.split(QDir::listSeparator(), Qt::SkipEmptyParts))
        add(path);

    const QString appDir = QCoreApplication::applicationDirPath();
    add(appDir + QStringLiteral("/plugins"));
    add(appDir + QStringLiteral("/../lib/qspanishtv/plugins"));
    add(appDir + QStringLiteral("/../lib64/qspanishtv/plugins"));
    add(QStringLiteral("/usr/local/lib/qspanishtv/plugins"));
    add(QStringLiteral("/usr/lib/qspanishtv/plugins"));
    add(userPluginDirectory());

    QDir().mkpath(userPluginDirectory());
    m_pluginDirectories = dirs;
}

void PluginManager::unloadPlugins()
{
    for (LoadedPlugin &plugin : m_loadedPlugins) {
        if (plugin.iface)
            plugin.iface->cancelPendingRequests();
        if (plugin.loader) {
            if (!plugin.loader->unload())
                qWarning() << "No se pudo descargar el plugin" << plugin.filePath
                           << plugin.loader->errorString();
            delete plugin.loader;
        }
    }
    m_loadedPlugins.clear();
    m_channelRecords.clear();
    m_channels.clear();
    m_plugins.clear();
}

void PluginManager::loadPlugins()
{
    m_reloading = true;
    unloadPlugins();

    QSet<QString> seenFiles;
    QSet<QString> pluginIds;
    QSet<QString> channelKeys;
    QStringList errors;

    for (const QString &directoryPath : m_pluginDirectories) {
        QDir directory(directoryPath);
        if (!directory.exists())
            continue;

        const QFileInfoList files = directory.entryInfoList(
            QDir::Files | QDir::Readable, QDir::Name);

        for (const QFileInfo &file : files) {
            // QLibrary::isLibrary() reconoce la extensión de cada plataforma:
            // .so en Linux, .dylib en macOS y .dll en Windows.
            if (!QLibrary::isLibrary(file.fileName()))
                continue;

            const QString canonical = file.canonicalFilePath();
            if (canonical.isEmpty() || seenFiles.contains(canonical))
                continue;
            seenFiles.insert(canonical);

            auto *loader = new QPluginLoader(canonical);
            const QJsonObject metadata = loader->metaData();
            if (metadata.value(QStringLiteral("IID")).toString() != QString::fromLatin1(kPluginIid)) {
                delete loader;
                continue;
            }

            QObject *instance = loader->instance();
            if (!instance) {
                const QString error = loader->errorString();
                errors.append(QStringLiteral("%1: %2").arg(file.fileName(), error));
                m_plugins.append(QVariantMap{
                    {QStringLiteral("id"), file.completeBaseName()},
                    {QStringLiteral("name"), file.fileName()},
                    {QStringLiteral("version"), QStringLiteral("—")},
                    {QStringLiteral("description"), QStringLiteral("No se pudo cargar la biblioteca.")},
                    {QStringLiteral("path"), canonical},
                    {QStringLiteral("channelCount"), 0},
                    {QStringLiteral("status"), QStringLiteral("error")},
                    {QStringLiteral("error"), error},
                });
                delete loader;
                continue;
            }

            auto *iface = qobject_cast<IChannelPlugin *>(instance);
            if (!iface) {
                const QString error = QStringLiteral("El plugin no implementa IChannelPlugin.");
                errors.append(QStringLiteral("%1: %2").arg(file.fileName(), error));
                delete loader;
                continue;
            }

            const QString pluginId = iface->pluginId().trimmed();
            if (pluginId.isEmpty() || pluginIds.contains(pluginId)) {
                const QString error = pluginId.isEmpty()
                    ? QStringLiteral("El plugin no declara un identificador.")
                    : QStringLiteral("Identificador de plugin duplicado: %1").arg(pluginId);
                errors.append(QStringLiteral("%1: %2").arg(file.fileName(), error));
                delete loader;
                continue;
            }
            pluginIds.insert(pluginId);

            LoadedPlugin loaded;
            loaded.filePath = canonical;
            loaded.loader = loader;
            loaded.iface = iface;

            QVariantMap info;
            info.insert(QStringLiteral("id"), pluginId);
            info.insert(QStringLiteral("name"), iface->pluginName().isEmpty()
                                                   ? pluginId
                                                   : iface->pluginName());
            info.insert(QStringLiteral("version"), iface->pluginVersion());
            info.insert(QStringLiteral("description"), iface->pluginDescription());
            info.insert(QStringLiteral("path"), canonical);
            info.insert(QStringLiteral("status"), QStringLiteral("loaded"));
            info.insert(QStringLiteral("error"), QString());

            const QList<ChannelInfo> pluginChannels = iface->channels();
            int loadedChannels = 0;
            for (const ChannelInfo &channel : pluginChannels) {
                if (channel.id.trimmed().isEmpty() || channel.name.trimmed().isEmpty()) {
                    errors.append(QStringLiteral("%1: canal sin id o nombre").arg(pluginId));
                    continue;
                }
                const QString key = pluginId + QLatin1Char('/') + channel.id;
                if (channelKeys.contains(key)) {
                    errors.append(QStringLiteral("%1: canal duplicado %2").arg(pluginId, channel.id));
                    continue;
                }
                channelKeys.insert(key);

                ChannelRecord record;
                record.info = channel;
                record.pluginId = pluginId;
                record.pluginName = info.value(QStringLiteral("name")).toString();
                record.pluginVersion = info.value(QStringLiteral("version")).toString();
                record.map = channel.toVariantMap();
                record.map.insert(QStringLiteral("key"), key);
                record.map.insert(QStringLiteral("pluginId"), pluginId);
                record.map.insert(QStringLiteral("pluginName"), record.pluginName);
                record.map.insert(QStringLiteral("pluginVersion"), record.pluginVersion);
                m_channelRecords.append(record);
                ++loadedChannels;
            }

            info.insert(QStringLiteral("channelCount"), loadedChannels);
            loaded.info = info;
            m_loadedPlugins.append(loaded);
            m_plugins.append(info);
        }
    }

    std::stable_sort(m_channelRecords.begin(), m_channelRecords.end(),
                     [](const ChannelRecord &a, const ChannelRecord &b) {
                         if (a.info.order != b.info.order)
                             return a.info.order < b.info.order;
                         return a.pluginName.localeAwareCompare(b.pluginName) < 0;
                     });

    m_channels.reserve(m_channelRecords.size());
    for (const ChannelRecord &record : std::as_const(m_channelRecords))
        m_channels.append(record.map);

    for (const QString &error : std::as_const(errors))
        qWarning() << "Plugin:" << error;

    rebuildWatcher();
    m_reloading = false;

    emit channelsChanged();
    emit pluginsChanged();
}

void PluginManager::rebuildWatcher()
{
    const QStringList watched = m_watcher->directories();
    if (!watched.isEmpty())
        m_watcher->removePaths(watched);

    QStringList existing;
    for (const QString &directory : std::as_const(m_pluginDirectories)) {
        if (QDir(directory).exists())
            existing.append(directory);
    }
    if (!existing.isEmpty())
        m_watcher->addPaths(existing);
}

const PluginManager::ChannelRecord *PluginManager::findChannel(const QString &key) const
{
    for (const ChannelRecord &record : m_channelRecords) {
        if (record.map.value(QStringLiteral("key")).toString() == key)
            return &record;
    }
    return nullptr;
}

const PluginManager::LoadedPlugin *PluginManager::findPlugin(const QString &pluginId) const
{
    for (const LoadedPlugin &plugin : m_loadedPlugins) {
        if (plugin.info.value(QStringLiteral("id")).toString() == pluginId)
            return &plugin;
    }
    return nullptr;
}

QString PluginManager::keyForChannel(const QString &pluginId, const QString &channelId) const
{
    return pluginId + QLatin1Char('/') + channelId;
}

void PluginManager::playChannel(const QString &pluginId, const QString &channelId)
{
    const QString key = keyForChannel(pluginId, channelId);
    const ChannelRecord *record = findChannel(key);
    if (!record) {
        setError(QStringLiteral("El canal %1/%2 no existe.").arg(pluginId, channelId));
        return;
    }

    const LoadedPlugin *plugin = findPlugin(pluginId);
    if (!plugin || !plugin->iface) {
        setError(QStringLiteral("El plugin %1 no está disponible.").arg(pluginId));
        return;
    }

    // Invalida cualquier respuesta anterior.
    m_pendingRequestId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString requestId = m_pendingRequestId;

    if (m_optimizeReply) {
        m_optimizeReply->abort();
        m_optimizeReply = nullptr;
    }
    if (m_probeReply) {
        m_probeReply->abort();
        m_probeReply = nullptr;
    }
    if (m_seekReply) {
        m_seekReply->abort();
        m_seekReply = nullptr;
    }

    m_currentKey = key;
    m_currentChannel = record->map;
    m_stream.clear();
    m_error.clear();
    m_loading = true;

    emit streamCleared();
    emit currentChannelChanged();
    emit streamChanged();
    emit errorChanged();
    emit loadingChanged();

    const QString channelIdCopy = channelId;
    IChannelPlugin *iface = plugin->iface;

    iface->resolveStream(
        channelIdCopy,
        m_network,
        [this, requestId](const QVariantMap &stream) {
            if (m_pendingRequestId != requestId)
                return;
            if (stream.value(QStringLiteral("url")).toString().trimmed().isEmpty()) {
                m_loading = false;
                m_stream.clear();
                m_error = QStringLiteral("El plugin no devolvió una URL de vídeo válida.");
                emit loadingChanged();
                emit streamChanged();
                emit errorChanged();
                emit streamFailed(m_error);
                return;
            }
            m_error.clear();
            m_stream = stream;
            optimizeStream(stream, requestId);
        },
        [this, requestId](const QString &error) {
            if (m_pendingRequestId != requestId)
                return;
            m_loading = false;
            m_stream.clear();
            m_error = error.isEmpty()
                ? QStringLiteral("No se pudo resolver la señal del canal.")
                : error;
            emit loadingChanged();
            emit streamChanged();
            emit errorChanged();
            emit streamFailed(m_error);
        });
}

void PluginManager::optimizeStream(const QVariantMap &stream, const QString &requestId)
{
    const QUrl url(stream.value(QStringLiteral("url")).toString());
    const bool isHttp = url.scheme() == QStringLiteral("http")
        || url.scheme() == QStringLiteral("https");

    // Las listas maestras de HLS traen varios perfiles y pistas que FFmpeg
    // analiza antes de empezar. Si se puede escoger una sola variante, el
    // canal arranca mucho antes. El resto de URLs se entregan tal cual.
    if (!isHttp || !url.path().endsWith(QStringLiteral(".m3u8"), Qt::CaseInsensitive)) {
        deliverStream(stream, requestId);
        return;
    }

    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(2500);
    applyStreamHeaders(request, stream);

    QNetworkReply *reply = m_network->get(request);
    m_optimizeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, stream, requestId] {
        if (m_optimizeReply == reply)
            m_optimizeReply = nullptr;
        reply->deleteLater();

        if (m_pendingRequestId != requestId)
            return;

        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || status != 200) {
            // Si la lista no se puede leer se entrega la original; el
            // reproductor la pedirá igualmente.
            deliverStream(stream, requestId);
            return;
        }

        const QByteArray masterPlaylist = reply->readAll();
        const QUrl masterUrl = reply->url();
        const bool variantsAreMuxed =
            stream.value(QStringLiteral("variantsAreMuxed")).toBool();

        const QSpanishTV::Hls::Playlist playlist =
            QSpanishTV::Hls::parsePlaylist(masterPlaylist, masterUrl);
        const QList<QSpanishTV::Hls::Variant> variants =
            QSpanishTV::Hls::playableVariants(playlist, variantsAreMuxed);

        if (!playlist.isMaster || variants.isEmpty()) {
            // Ya es una lista de segmentos: se puede calcular directamente la
            // posición del primer fotograma del directo.
            QVariantMap optimized = stream;
            const qint64 startPosition =
                QSpanishTV::Hls::liveStartPositionMs(masterPlaylist);
            if (startPosition > 0)
                optimized.insert(QStringLiteral("startPositionMs"), startPosition);
            deliverStream(optimized, requestId);
            return;
        }

        if (variants.size() == 1) {
            // No hay nada que medir: se usa la única variante disponible.
            constexpr qint64 kUnlimitedBandwidth = 64 * 1024 * 1024;
            finishOptimization(masterPlaylist, masterUrl, kUnlimitedBandwidth,
                               stream, requestId);
            return;
        }

        // La elección depende del ancho de banda: un perfil 1080p puede
        // tardar mucho en una conexión lenta. Se mide una vez por servidor y
        // se reutiliza durante unos minutos.
        const QString host = masterUrl.host();
        const auto cached = m_bandwidthCache.constFind(host);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (cached != m_bandwidthCache.constEnd()
            && now - cached->measuredAt < 5 * 60 * 1000) {
            finishOptimization(masterPlaylist, masterUrl, cached->bytesPerSecond,
                               stream, requestId);
            return;
        }

        probeBandwidth(masterPlaylist, masterUrl, stream, requestId);
    });
}

void PluginManager::probeBandwidth(const QByteArray &masterPlaylist,
                                   const QUrl &masterUrl,
                                   const QVariantMap &stream,
                                   const QString &requestId)
{
    const bool variantsAreMuxed =
        stream.value(QStringLiteral("variantsAreMuxed")).toBool();

    // Se mide con la variante más ligera para no gastar datos: su primer
    // segmento suele ocupar unos cientos de kilobytes.
    const QSpanishTV::Hls::Selection probe =
        QSpanishTV::Hls::lowestBandwidthVariant(masterPlaylist, masterUrl,
                                                variantsAreMuxed);
    if (!probe.isValid()) {
        finishOptimization(masterPlaylist, masterUrl, 0, stream, requestId);
        return;
    }

    QNetworkRequest playlistRequest(probe.variantUrl);
    playlistRequest.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                                 QNetworkRequest::NoLessSafeRedirectPolicy);
    playlistRequest.setTransferTimeout(2500);
    applyStreamHeaders(playlistRequest, stream);

    QNetworkReply *playlistReply = m_network->get(playlistRequest);
    m_probeReply = playlistReply;

    connect(playlistReply, &QNetworkReply::finished, this,
            [this, playlistReply, masterPlaylist, masterUrl, stream, requestId] {
        if (m_probeReply == playlistReply)
            m_probeReply = nullptr;
        playlistReply->deleteLater();

        if (m_pendingRequestId != requestId)
            return;

        const int playlistStatus =
            playlistReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (playlistReply->error() != QNetworkReply::NoError || playlistStatus != 200) {
            finishOptimization(masterPlaylist, masterUrl, 0, stream, requestId);
            return;
        }

        const QUrl segment = QSpanishTV::Hls::firstSegment(playlistReply->readAll(),
                                                           playlistReply->url());
        if (segment.isEmpty()) {
            finishOptimization(masterPlaylist, masterUrl, 0, stream, requestId);
            return;
        }

        QNetworkRequest segmentRequest(segment);
        segmentRequest.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                                    QNetworkRequest::NoLessSafeRedirectPolicy);
        // Un trozo del segmento basta para estimar la velocidad.
        segmentRequest.setRawHeader("Range", "bytes=0-524287");
        segmentRequest.setTransferTimeout(2500);
        applyStreamHeaders(segmentRequest, stream);

        QNetworkReply *segmentReply = m_network->get(segmentRequest);
        m_probeReply = segmentReply;

        const auto elapsed = std::make_shared<QElapsedTimer>();
        elapsed->start();
        const auto received = std::make_shared<qint64>(0);

        connect(segmentReply, &QNetworkReply::downloadProgress, this,
                [received](qint64 bytesReceived, qint64) { *received = bytesReceived; });

        // La medición nunca debe retrasar el arranque más de 800 ms.
        QTimer::singleShot(800, segmentReply, [segmentReply] {
            if (segmentReply->isRunning())
                segmentReply->abort();
        });

        connect(segmentReply, &QNetworkReply::finished, this,
                [this, segmentReply, elapsed, received, masterPlaylist, masterUrl,
                 stream, requestId] {
            if (m_probeReply == segmentReply)
                m_probeReply = nullptr;
            segmentReply->deleteLater();

            if (m_pendingRequestId != requestId)
                return;

            // Al abortar la petición, bytesAvailable() puede quedar a cero;
            // downloadProgress conserva lo que se llegó a recibir.
            const qint64 bytes = qMax(*received, segmentReply->bytesAvailable());
            const qint64 milliseconds = qMax<qint64>(elapsed->elapsed(), 50);
            const qint64 bytesPerSecond = bytes > 0 ? bytes * 1000 / milliseconds : 0;

            if (bytesPerSecond > 0) {
                m_bandwidthCache.insert(masterUrl.host(),
                                        BandwidthSample{bytesPerSecond,
                                                        QDateTime::currentMSecsSinceEpoch()});
            }

            finishOptimization(masterPlaylist, masterUrl, bytesPerSecond, stream,
                               requestId);
        });
    });
}

void PluginManager::finishOptimization(const QByteArray &masterPlaylist,
                                       const QUrl &masterUrl, qint64 bytesPerSecond,
                                       const QVariantMap &stream,
                                       const QString &requestId)
{
    const bool variantsAreMuxed =
        stream.value(QStringLiteral("variantsAreMuxed")).toBool();
    const QSpanishTV::Hls::Selection selection =
        QSpanishTV::Hls::selectForBandwidth(masterPlaylist, masterUrl, bytesPerSecond,
                                            variantsAreMuxed);

    QVariantMap optimized = stream;
    if (selection.isValid()) {
        if (!selection.hasExternalAudio()) {
            optimized.insert(QStringLiteral("url"), selection.variantUrl.toString());
        } else {
            // El canal separa audio y vídeo: se entrega una lista maestra
            // mínima con una sola variante y una sola pista de audio.
            const QString reduced = writeReducedPlaylist(
                QSpanishTV::Hls::reducedMasterPlaylist(selection));
            if (!reduced.isEmpty())
                optimized.insert(QStringLiteral("url"), reduced);
        }
    }

    if (!selection.isValid()) {
        deliverStream(optimized, requestId);
        return;
    }

    // La lista de segmentos de la variante elegida indica dónde empieza el
    // directo. Sin esa posición, el reproductor espera a que su reloj llegue
    // al primer fotograma (pueden ser decenas de segundos).
    fetchStartPosition(selection.variantUrl, optimized, requestId);
}

void PluginManager::fetchStartPosition(const QUrl &mediaPlaylistUrl,
                                       const QVariantMap &optimized,
                                       const QString &requestId)
{
    QNetworkRequest request(mediaPlaylistUrl);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(1500);
    applyStreamHeaders(request, optimized);

    QNetworkReply *reply = m_network->get(request);
    m_seekReply = reply;

    connect(reply, &QNetworkReply::finished, this,
            [this, reply, optimized, requestId] {
        if (m_seekReply == reply)
            m_seekReply = nullptr;
        reply->deleteLater();

        if (m_pendingRequestId != requestId)
            return;

        QVariantMap result = optimized;
        const int status =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() == QNetworkReply::NoError && status == 200) {
            const qint64 startPosition =
                QSpanishTV::Hls::liveStartPositionMs(reply->readAll());
            if (startPosition > 0)
                result.insert(QStringLiteral("startPositionMs"), startPosition);
        }
        // Sin la lista de segmentos no se sabe dónde empieza el directo: se
        // entrega sin posición y el reproductor arranca donde pueda.

        deliverStream(result, requestId);
    });
}

QString PluginManager::writeReducedPlaylist(const QByteArray &playlist)
{
    if (playlist.isEmpty())
        return {};

    // La lista se guarda en un archivo temporal con extensión .m3u8: FFmpeg
    // solo reconoce HLS por la extensión. Debe seguir existiendo mientras el
    // reproductor la use, así que se conserva hasta el siguiente canal.
    auto file = std::make_shared<QTemporaryFile>(
        QDir::tempPath() + QStringLiteral("/qspanishtv-hls-XXXXXX.m3u8"));
    file->setAutoRemove(true);

    if (!file->open())
        return {};
    if (file->write(playlist) != playlist.size() || !file->flush()) {
        file->remove();
        return {};
    }

    m_reducedPlaylist = std::move(file);
    return QUrl::fromLocalFile(m_reducedPlaylist->fileName()).toString();
}

void PluginManager::deliverStream(const QVariantMap &stream, const QString &requestId)
{
    if (m_pendingRequestId != requestId)
        return;

    m_loading = false;
    m_error.clear();
    m_stream = stream;
    emit loadingChanged();
    emit errorChanged();
    emit streamChanged();
    emit streamReady(m_stream);
}

void PluginManager::playByKey(const QString &key)
{
    const int separator = key.indexOf(QLatin1Char('/'));
    if (separator <= 0)
        return;
    playChannel(key.left(separator), key.mid(separator + 1));
}

void PluginManager::retry()
{
    if (!m_currentKey.isEmpty())
        playByKey(m_currentKey);
}

void PluginManager::stop()
{
    m_pendingRequestId.clear();
    if (m_optimizeReply) {
        m_optimizeReply->abort();
        m_optimizeReply = nullptr;
    }
    if (m_probeReply) {
        m_probeReply->abort();
        m_probeReply = nullptr;
    }
    if (m_seekReply) {
        m_seekReply->abort();
        m_seekReply = nullptr;
    }
    for (LoadedPlugin &plugin : m_loadedPlugins) {
        if (plugin.iface)
            plugin.iface->cancelPendingRequests();
    }

    const bool hadStream = !m_stream.isEmpty();
    const bool wasLoading = m_loading;
    m_stream.clear();
    m_loading = false;

    if (wasLoading)
        emit loadingChanged();
    if (hadStream)
        emit streamChanged();
    emit streamCleared();
}

void PluginManager::reloadPlugins()
{
    if (m_reloading)
        return;

    stop();
    m_currentKey.clear();
    m_currentChannel.clear();
    m_error.clear();
    emit currentChannelChanged();
    emit errorChanged();

    loadPlugins();

    int loaded = 0;
    int errors = 0;
    int channels = 0;
    for (const QVariant &entry : std::as_const(m_plugins)) {
        const QVariantMap map = entry.toMap();
        if (map.value(QStringLiteral("status")).toString() == QStringLiteral("loaded"))
            ++loaded;
        else
            ++errors;
    }
    channels = m_channels.size();

    QString summary = QStringLiteral("%1 plugin%2 · %3 canal%4")
                          .arg(loaded)
                          .arg(loaded == 1 ? QString() : QStringLiteral("s"))
                          .arg(channels)
                          .arg(channels == 1 ? QString() : QStringLiteral("es"));
    if (errors > 0)
        summary += QStringLiteral(" · %1 con error").arg(errors);

    emit pluginsReloaded(summary);
    emit toast(summary);
}

void PluginManager::openPluginFolder()
{
    const QString directory = userPluginDirectory();
    QDir().mkpath(directory);
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(directory)))
        qWarning() << "No se pudo abrir la carpeta de plugins" << directory;
}

void PluginManager::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}
