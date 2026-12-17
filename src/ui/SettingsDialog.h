#pragma once

#include <QDialog>

class IconButton;
class PillButton;
class PluginManager;
class PipController;
class QLabel;
class QVBoxLayout;
class SettingsStore;
class ToggleSwitch;
class VolumeSlider;

/** Panel de ajustes: reproducción, plugins, PiP y acerca de. */
class SettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    SettingsDialog(PluginManager *plugins, PipController *pip, SettingsStore *settings,
                   QWidget *parent = nullptr);

    void refresh();

protected:
    void showEvent(QShowEvent *event) override;

private:
    QWidget *buildPlaybackCard();
    QWidget *buildPluginsCard();
    QWidget *buildPipCard();
    QWidget *buildAboutCard();
    void refreshPlugins();
    void refreshPip();

    PluginManager *m_plugins = nullptr;
    PipController *m_pip = nullptr;
    SettingsStore *m_settings = nullptr;

    VolumeSlider *m_volume = nullptr;
    QLabel *m_volumeValue = nullptr;
    ToggleSwitch *m_lastChannel = nullptr;
    ToggleSwitch *m_autoPip = nullptr;

    QLabel *m_pluginSummary = nullptr;
    QWidget *m_pluginList = nullptr;
    QVBoxLayout *m_pluginLayout = nullptr;
    QLabel *m_userDirectory = nullptr;

    QLabel *m_pipDot = nullptr;
    QLabel *m_pipActive = nullptr;
    QLabel *m_pipBackend = nullptr;
    QLabel *m_pipStatus = nullptr;
    PillButton *m_pipToggle = nullptr;

    QLabel *m_channelCount = nullptr;
    QLabel *m_configPath = nullptr;
};
