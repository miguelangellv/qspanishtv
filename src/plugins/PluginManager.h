#pragma once

#include "plugins/ChannelPluginInterface.h"

#include <QObject>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QVariantList>
#include <QVariantMap>
#include <QStringList>
#include <QUrl>

#include <memory>

class QFileSystemWatcher;
class QNetworkAccessManager;
class QNetworkReply;
class QPluginLoader;
class QTemporaryFile;
class QTimer;

/**
 * Descubre, carga y orquesta los plugins de canales.
 *
 * Los plugins se buscan en varias rutas (junto al ejecutable, en la ruta de
 * instalación y en el directorio de datos del usuario). El directorio del
 * usuario se vigila con QFileSystemWatcher: al copiar un .so nuevo, la app
 * recarga los plugins automáticamente.
 */
class PluginManager final : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList channels READ channels NOTIFY channelsChanged)
    Q_PROPERTY(QVariantList plugins READ plugins NOTIFY pluginsChanged)
    Q_PROPERTY(QStringList pluginDirectories READ pluginDirectories CONSTANT)
    Q_PROPERTY(QString userPluginDirectory READ userPluginDirectory CONSTANT)
    Q_PROPERTY(QVariantMap currentChannel READ currentChannel NOTIFY currentChannelChanged)
    Q_PROPERTY(QVariantMap stream READ stream NOTIFY streamChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(int channelCount READ channelCount NOTIFY channelsChanged)
    Q_PROPERTY(bool hasChannels READ hasChannels NOTIFY channelsChanged)
    Q_PROPERTY(bool hasPlugins READ hasPlugins NOTIFY pluginsChanged)

public:
    explicit PluginManager(QObject *parent = nullptr);
    ~PluginManager() override;

    QVariantList channels() const { return m_channels; }
    QVariantList plugins() const { return m_plugins; }
    QStringList pluginDirectories() const { return m_pluginDirectories; }
    QString userPluginDirectory() const;
    QVariantMap currentChannel() const { return m_currentChannel; }
    QVariantMap stream() const { return m_stream; }
    bool isLoading() const { return m_loading; }
    QString error() const { return m_error; }
    int channelCount() const { return m_channels.size(); }
    bool hasChannels() const { return !m_channels.isEmpty(); }
    bool hasPlugins() const { return !m_plugins.isEmpty(); }

    Q_INVOKABLE void playChannel(const QString &pluginId, const QString &channelId);
    Q_INVOKABLE void playByKey(const QString &key);
    Q_INVOKABLE void retry();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void reloadPlugins();
    Q_INVOKABLE void openPluginFolder();
    Q_INVOKABLE QString keyForChannel(const QString &pluginId, const QString &channelId) const;

signals:
    void channelsChanged();
    void pluginsChanged();
    void currentChannelChanged();
    void streamChanged();
    void loadingChanged();
    void errorChanged();

    void streamReady(const QVariantMap &stream);
    void streamFailed(const QString &error);
    void streamCleared();
    void pluginsReloaded(const QString &summary);
    void toast(const QString &message);

private:
    struct LoadedPlugin
    {
        QString filePath;
        QPluginLoader *loader = nullptr;
        IChannelPlugin *iface = nullptr;
        QVariantMap info;
    };

    struct ChannelRecord
    {
        ChannelInfo info;
        QString pluginId;
        QString pluginName;
        QString pluginVersion;
        QVariantMap map;
    };

    void discoverPluginDirectories();
    void loadPlugins();
    void unloadPlugins();
    void rebuildWatcher();
    void setError(const QString &error);
    const ChannelRecord *findChannel(const QString &key) const;
    const LoadedPlugin *findPlugin(const QString &pluginId) const;
    void deliverStream(const QVariantMap &stream, const QString &requestId);
    void optimizeStream(const QVariantMap &stream, const QString &requestId);
    void probeBandwidth(const QByteArray &masterPlaylist, const QUrl &masterUrl,
                        const QVariantMap &stream, const QString &requestId);
    void finishOptimization(const QByteArray &masterPlaylist, const QUrl &masterUrl,
                            qint64 bytesPerSecond, const QVariantMap &stream,
                            const QString &requestId);
    void fetchStartPosition(const QUrl &mediaPlaylistUrl, const QVariantMap &optimized,
                            const QString &requestId);
    QString writeReducedPlaylist(const QByteArray &playlist);

    QNetworkAccessManager *m_network = nullptr;
    QFileSystemWatcher *m_watcher = nullptr;
    QTimer *m_reloadTimer = nullptr;
    QList<LoadedPlugin> m_loadedPlugins;
    QList<ChannelRecord> m_channelRecords;
    QVariantList m_channels;
    QVariantList m_plugins;
    QStringList m_pluginDirectories;

    QString m_pendingRequestId;
    QString m_currentKey;
    QVariantMap m_currentChannel;
    QVariantMap m_stream;
    bool m_loading = false;
    QString m_error;
    bool m_reloading = false;
    QNetworkReply *m_optimizeReply = nullptr;
    QNetworkReply *m_probeReply = nullptr;
    QNetworkReply *m_seekReply = nullptr;
    struct BandwidthSample
    {
        qint64 bytesPerSecond = 0;
        qint64 measuredAt = 0;
    };
    QHash<QString, BandwidthSample> m_bandwidthCache;
    // Lista maestra mínima que se entrega al reproductor cuando el canal separa
    // audio y vídeo. Debe seguir existiendo mientras dure la reproducción.
    std::shared_ptr<QTemporaryFile> m_reducedPlaylist;
};
