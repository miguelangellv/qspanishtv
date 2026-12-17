#pragma once

#include <QObject>
#include <QSettings>
#include <QString>

/**
 * Preferencias pequeñas y persistentes (QSettings).
 */
class SettingsStore final : public QObject
{
    Q_OBJECT

    Q_PROPERTY(qreal volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(QString lastChannelKey READ lastChannelKey WRITE setLastChannelKey NOTIFY lastChannelKeyChanged)
    Q_PROPERTY(bool hasLastChannel READ hasLastChannel NOTIFY lastChannelKeyChanged)
    Q_PROPERTY(bool startWithLastChannel READ startWithLastChannel WRITE setStartWithLastChannel NOTIFY startWithLastChannelChanged)
    Q_PROPERTY(bool autoPip READ autoPip WRITE setAutoPip NOTIFY autoPipChanged)
    Q_PROPERTY(QString configPath READ configPath CONSTANT)

public:
    explicit SettingsStore(QObject *parent = nullptr);

    qreal volume() const { return m_volume; }
    void setVolume(qreal volume);

    bool muted() const { return m_muted; }
    void setMuted(bool muted);

    QString lastChannelKey() const { return m_lastChannelKey; }
    void setLastChannelKey(const QString &key);

    bool hasLastChannel() const { return !m_lastChannelKey.isEmpty(); }

    bool startWithLastChannel() const { return m_startWithLastChannel; }
    void setStartWithLastChannel(bool value);

    bool autoPip() const { return m_autoPip; }
    void setAutoPip(bool value);

    QString configPath() const { return m_settings.fileName(); }

    Q_INVOKABLE void clearLastChannel();

signals:
    void volumeChanged();
    void mutedChanged();
    void lastChannelKeyChanged();
    void startWithLastChannelChanged();
    void autoPipChanged();

private:
    void persist(const QString &key, const QVariant &value);

    QSettings m_settings;
    qreal m_volume = 0.8;
    bool m_muted = false;
    QString m_lastChannelKey;
    bool m_startWithLastChannel = true;
    bool m_autoPip = false;
};
