#pragma once

#include <QHash>
#include <QObject>
#include <QPixmap>
#include <QSet>
#include <QString>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

/**
 * Descarga y cachea los logos remotos de los canales.
 *
 * Los plugins publican una URL de logo. Las peticiones son asíncronas y se
 * comparten entre todos los widgets: cada logo se descarga una sola vez.
 */
class LogoCache final : public QObject
{
    Q_OBJECT

public:
    static LogoCache &instance();

    /** Devuelve el logo ya descargado, o un pixmap nulo si aún no está. */
    QPixmap pixmap(const QUrl &url) const;

    /** Pide el logo si no está en caché ni en curso. */
    void request(const QUrl &url);

signals:
    void loaded(const QString &url);

private:
    explicit LogoCache(QObject *parent = nullptr);

    void handleReply(QNetworkReply *reply, const QString &key);

    QNetworkAccessManager *m_network = nullptr;
    QHash<QString, QPixmap> m_cache;
    QSet<QString> m_pending;
};
