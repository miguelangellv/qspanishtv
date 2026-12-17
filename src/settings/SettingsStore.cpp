#include "settings/SettingsStore.h"

#include <algorithm>

SettingsStore::SettingsStore(QObject *parent)
    : QObject(parent)
{
    m_volume = std::clamp(m_settings.value(QStringLiteral("playback/volume"), 0.8).toDouble(), 0.0, 1.0);
    m_muted = m_settings.value(QStringLiteral("playback/muted"), false).toBool();
    m_lastChannelKey = m_settings.value(QStringLiteral("playback/lastChannel")).toString();
    m_startWithLastChannel = m_settings.value(QStringLiteral("playback/startWithLastChannel"), true).toBool();
    m_autoPip = m_settings.value(QStringLiteral("playback/autoPip"), false).toBool();
}

void SettingsStore::persist(const QString &key, const QVariant &value)
{
    m_settings.setValue(key, value);
}

void SettingsStore::setVolume(qreal volume)
{
    volume = std::clamp(volume, 0.0, 1.0);
    if (qFuzzyCompare(m_volume, volume))
        return;
    m_volume = volume;
    persist(QStringLiteral("playback/volume"), m_volume);
    emit volumeChanged();
}

void SettingsStore::setMuted(bool muted)
{
    if (m_muted == muted)
        return;
    m_muted = muted;
    persist(QStringLiteral("playback/muted"), m_muted);
    emit mutedChanged();
}

void SettingsStore::setLastChannelKey(const QString &key)
{
    if (m_lastChannelKey == key)
        return;
    m_lastChannelKey = key;
    persist(QStringLiteral("playback/lastChannel"), m_lastChannelKey);
    emit lastChannelKeyChanged();
}

void SettingsStore::setStartWithLastChannel(bool value)
{
    if (m_startWithLastChannel == value)
        return;
    m_startWithLastChannel = value;
    persist(QStringLiteral("playback/startWithLastChannel"), m_startWithLastChannel);
    emit startWithLastChannelChanged();
}

void SettingsStore::setAutoPip(bool value)
{
    if (m_autoPip == value)
        return;
    m_autoPip = value;
    persist(QStringLiteral("playback/autoPip"), m_autoPip);
    emit autoPipChanged();
}

void SettingsStore::clearLastChannel()
{
    setLastChannelKey({});
}
