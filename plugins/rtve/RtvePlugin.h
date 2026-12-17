#pragma once

#include "plugins/ChannelPluginInterface.h"

#include <QObject>
#include <QSet>
#include <QUrl>

class QNetworkReply;

/**
 * Plugin de RTVE.
 *
 * Los canales públicos de RTVE emiten por HLS desde rtvelivestream.rtve.es.
 * La URL es fija, así que el plugin podría devolverla directamente; además
 * consulta la API de directos para añadir el título del programa y la imagen
 * de portada. Si la API falla, el canal se reproduce igualmente.
 */
class RtvePlugin final : public QObject, public IChannelPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QSPANISHTV_CHANNEL_PLUGIN_IID FILE "rtve.json")
    Q_INTERFACES(IChannelPlugin)

public:
    explicit RtvePlugin(QObject *parent = nullptr);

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
        QString permalink;
        QUrl streamUrl;
        ChannelInfo info;
    };

    const LiveChannel *findChannel(const QString &id) const;

    QList<LiveChannel> m_channels;
    QSet<QNetworkReply *> m_pending;
};
