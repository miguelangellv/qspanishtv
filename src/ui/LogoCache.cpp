#include "ui/LogoCache.h"

#include <QImage>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

LogoCache &LogoCache::instance()
{
    static LogoCache cache;
    return cache;
}

LogoCache::LogoCache(QObject *parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
{
    m_network->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
}

QPixmap LogoCache::pixmap(const QUrl &url) const
{
    return m_cache.value(url.toString());
}

void LogoCache::request(const QUrl &url)
{
    if (!url.isValid() || url.isEmpty())
        return;

    const QString key = url.toString();
    if (m_cache.contains(key) || m_pending.contains(key))
        return;

    m_pending.insert(key);

    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(8000);
    request.setRawHeader("User-Agent",
                         "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
                         "(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36");

    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, key] {
        handleReply(reply, key);
    });
}

void LogoCache::handleReply(QNetworkReply *reply, const QString &key)
{
    m_pending.remove(key);
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError)
        return;

    QImage image;
    if (!image.loadFromData(reply->readAll()))
        return;

    if (image.width() > 256 || image.height() > 256)
        image = image.scaled(256, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    m_cache.insert(key, QPixmap::fromImage(image));
    emit loaded(key);
}
