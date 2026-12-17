#pragma once

#include <QMediaPlayer>
#include <QVariantMap>
#include <QWidget>

class DiscoverView;
class PipController;
class PipWindow;
class PlayerView;
class PluginManager;
class QAudioOutput;
class QStackedWidget;
class SettingsDialog;
class SettingsStore;
class Sidebar;
class Toast;
class TopBar;
class TrayIcon;

/** Ventana principal de QSpanishTV. */
class MainWindow final : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(PluginManager *plugins, PipController *pip, SettingsStore *settings,
                        QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void buildUi();
    void buildMedia();
    void wireSignals();
    void installShortcuts();

    QVariantMap currentChannel() const;
    QString currentChannelKey() const;

    void playChannel(const QVariantMap &channel);
    void setDiscoverVisible(bool visible);
    void updateHeader();
    void updateWindowTitle();

    void togglePlayback();
    void toggleMute();
    void togglePip();
    void enterPip();
    void leavePip();
    void restoreMainWindow();
    void hideToTray();
    void enterFullscreen();
    void exitFullscreen();
    void toggleFullscreen();
    void updateVideoOutput();

    void openChannelWebsite();
    void openSettings();
    void autoplayLastChannel();

    void applyPendingStartPosition();
    void tryEnterAutoPip();
    void showToast(const QString &message, const QString &tone = QStringLiteral("info"));
    void updateTray();
    bool settingsVisible() const;

    PluginManager *m_plugins = nullptr;
    PipController *m_pip = nullptr;
    SettingsStore *m_settings = nullptr;

    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audio = nullptr;

    Sidebar *m_sidebar = nullptr;
    TopBar *m_topBar = nullptr;
    QStackedWidget *m_stack = nullptr;
    DiscoverView *m_discover = nullptr;
    PlayerView *m_playerView = nullptr;
    PipWindow *m_pipWindow = nullptr;
    SettingsDialog *m_settingsDialog = nullptr;
    Toast *m_toast = nullptr;
    TrayIcon *m_tray = nullptr;

    bool m_discoverVisible = true;
    bool m_fullscreen = false;
    bool m_quitting = false;
    bool m_autoPipPending = false;
    bool m_autoPlayAttempted = false;
    bool m_syncingAudio = false;
    qint64 m_pendingStartPosition = 0;
};
