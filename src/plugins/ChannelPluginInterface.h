#pragma once

#include <QList>
#include <QString>
#include <QUrl>
#include <QVariantMap>
#include <QtPlugin>
#include <functional>

class QNetworkAccessManager;

/**
 * Metadatos de un canal ofrecido por un plugin.
 *
 * Los plugins no tienen que saber nada de QML: devuelven esta estructura y la
 * aplicación la convierte en un QVariantMap para la interfaz.
 */
struct ChannelInfo
{
    QString id;
    QString name;
    QString shortName;
    QString category;
    QString description;
    QString color = QStringLiteral("#ff5a36");
    QString textColor = QStringLiteral("#ffffff");
    QString logoUrl;
    QString website;
    int order = 0;

    QVariantMap toVariantMap() const
    {
        QVariantMap map;
        map.insert(QStringLiteral("id"), id);
        map.insert(QStringLiteral("name"), name);
        map.insert(QStringLiteral("shortName"), shortName.isEmpty() ? name.left(3).toUpper() : shortName);
        map.insert(QStringLiteral("category"), category);
        map.insert(QStringLiteral("description"), description);
        map.insert(QStringLiteral("color"), color);
        map.insert(QStringLiteral("textColor"), textColor);
        map.insert(QStringLiteral("logoUrl"), logoUrl);
        map.insert(QStringLiteral("website"), website);
        map.insert(QStringLiteral("order"), order);
        return map;
    }
};

/**
 * Interfaz que implementa cada plugin de canal.
 *
 * Un plugin se carga con QPluginLoader desde <bin>/plugins o desde
 * ~/.local/share/qspanishtv/plugins. La app no se recompila para añadir uno.
 *
 * resolveStream() es asíncrono. El plugin debe llamar exactamente a uno de los
 * callbacks cuando termine. Si la app cancela la petición, puede ignorar el
 * callback: el gestor comprueba el identificador de petición.
 */
class IChannelPlugin
{
public:
    virtual ~IChannelPlugin() = default;

    virtual QString pluginId() const = 0;
    virtual QString pluginName() const = 0;
    virtual QString pluginVersion() const = 0;
    virtual QString pluginDescription() const = 0;

    virtual QList<ChannelInfo> channels() const = 0;

    virtual void resolveStream(const QString &channelId,
                               QNetworkAccessManager *network,
                               std::function<void(const QVariantMap &stream)> onSuccess,
                               std::function<void(const QString &error)> onError) = 0;

    /**
     * Cancela las peticiones en curso. Es opcional, pero evita que un plugin
     * siga trabajando cuando el usuario cambia de canal o recarga plugins.
     */
    virtual void cancelPendingRequests() {}
};

#define QSPANISHTV_CHANNEL_PLUGIN_IID "org.qspanishtv.ChannelPlugin/1.0"

Q_DECLARE_INTERFACE(IChannelPlugin, QSPANISHTV_CHANNEL_PLUGIN_IID)
