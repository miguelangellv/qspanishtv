#pragma once

#include <QVariantList>
#include <QVariantMap>
#include <QWidget>

class PluginManager;
class QLabel;
class QScrollArea;
class QVBoxLayout;
class SidebarChannelItem;
class NavButton;

/** Barra lateral: marca, acceso a Descubrir, lista de canales y ajustes. */
class Sidebar final : public QWidget
{
    Q_OBJECT

public:
    explicit Sidebar(PluginManager *plugins, QWidget *parent = nullptr);

    void setChannels(const QVariantList &channels);
    void setCurrentKey(const QString &key);
    void setDiscoverActive(bool active);
    void refreshPluginSummary();

signals:
    void channelActivated(const QVariantMap &channel);
    void openDiscover();
    void openSettings();
    void openPlugins();
    void reloadPlugins();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void rebuildChannels();

    PluginManager *m_plugins = nullptr;
    QScrollArea *m_scroll = nullptr;
    QWidget *m_channelContainer = nullptr;
    QVBoxLayout *m_channelLayout = nullptr;
    QLabel *m_channelCount = nullptr;
    QLabel *m_pluginSummary = nullptr;
    QLabel *m_channelSummary = nullptr;
    QVariantList m_channels;
    QString m_currentKey;
    QList<SidebarChannelItem *> m_items;
    NavButton *m_discoverButton = nullptr;
};
