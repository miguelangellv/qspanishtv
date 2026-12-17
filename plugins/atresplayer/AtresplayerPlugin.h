#pragma once

#include "plugins/ChannelPluginInterface.h"

#include <QObject>
#include <QSet>

class QNetworkReply;

/**
 * Plugin de Atresplayer.
 *
 * Atresplayer no publica una lista M3U estática: la señal se obtiene de su API
 * de reproductor y lleva un token temporal ligado a la IP. Por eso el plugin
 * resuelve la URL en cada reproducción, en vez de guardarla.
 */
class AtresplayerPlugin final : public QObject, public IChannelPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QSPANISHTV_CHANNEL_PLUGIN_IID FILE "atresplayer.json")
    Q_INTERFACES(IChannelPlugin)

public:
    explicit AtresplayerPlugin(QObject *parent = nullptr);

    QString pluginId() const override;
    QString pluginName() const override;
    QString pluginVersion() const override;
    QString pluginDescription() const override;
    QList<ChannelInfo> channels() const override;

    void resolveStream(const QString &channelId,
                       QNetworkAccessManager *network,
                       std::function<void(const QVariantMap &stream)> onSuccess,
                       std::function<void(const QString &error)> onError) override;
    void cancelPendingRequests() override;

private:
    struct LiveChannel
    {
        QString id;
        QString pageId;
        ChannelInfo info;
    };

    const LiveChannel *findChannel(const QString &id) const;

    QList<LiveChannel> m_channels;
    QSet<QNetworkReply *> m_pending;
};
