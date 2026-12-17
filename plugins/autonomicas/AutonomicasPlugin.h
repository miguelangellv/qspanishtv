#pragma once

#include "plugins/ChannelPluginInterface.h"

#include <QObject>
#include <QSet>
#include <QUrl>

class QNetworkReply;

/**
 * Plugin de televisiones públicas autonómicas.
 *
 * Cada canal emite por HLS desde su propia plataforma. Casi todas las URL son
 * fijas e independientes de la IP, así que se devuelven directamente. CMM, en
 * cambio, publica una URL firmada de corta duración y hay que resolverla en
 * cada reproducción. Algunas cadenas solo permiten el acceso desde España.
 */
class AutonomicasPlugin final : public QObject, public IChannelPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QSPANISHTV_CHANNEL_PLUGIN_IID FILE "autonomicas.json")
    Q_INTERFACES(IChannelPlugin)

public:
    explicit AutonomicasPlugin(QObject *parent = nullptr);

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
        QUrl streamUrl;
        ChannelInfo info;
    };

    const LiveChannel *findChannel(const QString &id) const;
    void resolveCmm(QNetworkAccessManager *network,
                    const LiveChannel *channel,
                    std::function<void(const QVariantMap &stream)> onSuccess,
                    std::function<void(const QString &error)> onError);

    QList<LiveChannel> m_channels;
    QSet<QNetworkReply *> m_pending;
};
