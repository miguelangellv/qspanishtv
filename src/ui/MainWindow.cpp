#include "ui/MainWindow.h"

#include "pip/PipController.h"
#include "plugins/PluginManager.h"
#include "settings/SettingsStore.h"
#include "ui/DiscoverView.h"
#include "ui/PipWindow.h"
#include "ui/PlayerView.h"
#include "ui/SettingsDialog.h"
#include "ui/Sidebar.h"
#include "ui/Theme.h"
#include "ui/Toast.h"
#include "ui/TopBar.h"
#include "ui/TrayIcon.h"

#include <QAudioOutput>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QPlaybackOptions>
#include <QResizeEvent>
#include <QShortcut>
#include <QStackedWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWindow>

MainWindow::MainWindow(PluginManager *plugins, PipController *pip, SettingsStore *settings,
                       QWidget *parent)
    : QWidget(parent)
    , m_plugins(plugins)
    , m_pip(pip)
    , m_settings(settings)
{
    setObjectName(QStringLiteral("mainWindow"));
    setStyleSheet(QStringLiteral("QWidget#mainWindow { background: #1b1e20; }"));
    setWindowTitle(QStringLiteral("QSpanishTV"));
    resize(1420, 880);
    setMinimumSize(1040, 700);

    buildUi();
    buildMedia();
    wireSignals();
    installShortcuts();

    m_tray = new TrayIcon(this);
    m_tray->show();

    connect(m_tray, &TrayIcon::toggleRequested, this, [this] {
        if (m_pip->isActive())
            restoreMainWindow();
        else
            enterPip();
    });
    connect(m_tray, &TrayIcon::restoreRequested, this, &MainWindow::restoreMainWindow);
    connect(m_tray, &TrayIcon::closePipRequested, this, &MainWindow::leavePip);
    connect(m_tray, &TrayIcon::quitRequested, this, [this] { close(); });

    m_pipWindow->winId();
    m_pip->setWindow(m_pipWindow->windowHandle());

    updateHeader();
    updateWindowTitle();
    updateTray();

    QTimer::singleShot(0, this, &MainWindow::autoplayLastChannel);
}

MainWindow::~MainWindow()
{
    delete m_pipWindow;
}

void MainWindow::buildUi()
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_sidebar = new Sidebar(m_plugins, this);
    root->addWidget(m_sidebar);

    auto *right = new QVBoxLayout;
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(0);

    m_topBar = new TopBar;
    right->addWidget(m_topBar);

    m_stack = new QStackedWidget;
    m_discover = new DiscoverView;
    m_playerView = new PlayerView;
    m_stack->addWidget(m_discover);
    m_stack->addWidget(m_playerView);
    right->addWidget(m_stack, 1);

    root->addLayout(right, 1);

    m_pipWindow = new PipWindow(nullptr);
    m_toast = new Toast(this);

    connect(m_sidebar, &Sidebar::channelActivated, this, &MainWindow::playChannel);
    connect(m_sidebar, &Sidebar::openDiscover, this, [this] { setDiscoverVisible(true); });
    connect(m_sidebar, &Sidebar::openSettings, this, &MainWindow::openSettings);
    connect(m_sidebar, &Sidebar::openPlugins, this, [this] { m_plugins->openPluginFolder(); });
    connect(m_sidebar, &Sidebar::reloadPlugins, this, [this] { m_plugins->reloadPlugins(); });

    connect(m_topBar, &TopBar::searchChanged, this, [this](const QString &text) {
        m_discover->setSearchText(text);
    });
    connect(m_topBar, &TopBar::reloadPlugins, this, [this] { m_plugins->reloadPlugins(); });
    connect(m_topBar, &TopBar::openSettings, this, &MainWindow::openSettings);

    connect(m_discover, &DiscoverView::channelActivated, this, &MainWindow::playChannel);
    connect(m_discover, &DiscoverView::openPlugins, this,
            [this] { m_plugins->openPluginFolder(); });

    connect(m_playerView, &PlayerView::togglePip, this, &MainWindow::togglePip);
    connect(m_playerView, &PlayerView::toggleFullscreen, this, &MainWindow::toggleFullscreen);
    connect(m_playerView, &PlayerView::retryRequested, this, [this] { m_plugins->retry(); });
    connect(m_playerView, &PlayerView::openWebsiteRequested, this,
            &MainWindow::openChannelWebsite);

    connect(m_pipWindow, &PipWindow::restoreRequested, this, &MainWindow::restoreMainWindow);
    connect(m_pipWindow, &PipWindow::closeRequested, this, &MainWindow::leavePip);

    m_sidebar->setChannels(m_plugins->channels());
    m_discover->setChannels(m_plugins->channels());
    setDiscoverVisible(true);
}

void MainWindow::buildMedia()
{
    m_player = new QMediaPlayer(this);
    m_audio = new QAudioOutput(this);
    m_player->setAudioOutput(m_audio);

    auto options = m_player->playbackOptions();
    options.setPlaybackIntent(QPlaybackOptions::PlaybackIntent::LowLatencyStreaming);
    options.setProbeSize(256 * 1024);
    m_player->setPlaybackOptions(options);

    m_audio->setVolume(m_settings->volume());
    m_audio->setMuted(m_settings->muted());

    m_playerView->setPlayer(m_player);
    m_playerView->setAudioOutput(m_audio);
    m_pipWindow->setPlayer(m_player);
    m_pipWindow->setAudioOutput(m_audio);

    updateVideoOutput();
}

void MainWindow::wireSignals()
{
    connect(m_settings, &SettingsStore::volumeChanged, this, [this] {
        if (qAbs(m_audio->volume() - m_settings->volume()) > 0.001)
            m_audio->setVolume(m_settings->volume());
    });
    connect(m_settings, &SettingsStore::mutedChanged, this, [this] {
        if (m_audio->isMuted() != m_settings->muted())
            m_audio->setMuted(m_settings->muted());
    });
    connect(m_audio, &QAudioOutput::volumeChanged, this, [this](qreal volume) {
        if (m_syncingAudio)
            return;
        m_syncingAudio = true;
        if (qAbs(m_settings->volume() - volume) > 0.001)
            m_settings->setVolume(volume);
        m_syncingAudio = false;
    });
    connect(m_audio, &QAudioOutput::mutedChanged, this, [this](bool muted) {
        if (m_syncingAudio)
            return;
        m_syncingAudio = true;
        if (m_settings->muted() != muted)
            m_settings->setMuted(muted);
        m_syncingAudio = false;
    });

    connect(m_player, &QMediaPlayer::hasVideoChanged, this, &MainWindow::tryEnterAutoPip);
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, &MainWindow::tryEnterAutoPip);
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this,
            &MainWindow::applyPendingStartPosition);
    connect(m_player, &QMediaPlayer::seekableChanged, this,
            &MainWindow::applyPendingStartPosition);

    connect(m_plugins, &PluginManager::loadingChanged, this, [this] {
        const bool loading = m_plugins->isLoading();
        m_playerView->setLoading(loading);
        if (loading) {
            m_playerView->setError({});
            setDiscoverVisible(false);
        }
    });
    connect(m_player, &QMediaPlayer::errorOccurred, this,
            [this](QMediaPlayer::Error error, const QString &errorString) {
                if (error == QMediaPlayer::NoError)
                    return;
                showToast(errorString.isEmpty() ? QStringLiteral("No se pudo reproducir el vídeo.")
                                                : errorString,
                          QStringLiteral("error"));
            });

    connect(m_plugins, &PluginManager::streamReady, this, [this](const QVariantMap &stream) {
        const QUrl url(stream.value(QStringLiteral("url")).toString());
        if (url.isEmpty())
            return;

        setDiscoverVisible(false);
        m_playerView->setLoading(false);
        m_playerView->setError({});
        m_playerView->setStream(stream);
        m_pendingStartPosition =
            qMax<qint64>(0, stream.value(QStringLiteral("startPositionMs")).toLongLong());
        m_player->setSource(url);
        m_player->play();

        if (m_settings->autoPip() && !m_pip->isActive()) {
            m_autoPipPending = true;
            tryEnterAutoPip();
        }
    });

    connect(m_plugins, &PluginManager::streamCleared, this, [this] {
        m_autoPipPending = false;
        m_pendingStartPosition = 0;
        m_player->stop();
        m_player->setSource(QUrl());
        m_playerView->setLoading(false);
        m_playerView->setError({});
        m_playerView->setStream({});
    });

    connect(m_plugins, &PluginManager::streamFailed, this, [this](const QString &error) {
        m_autoPipPending = false;
        m_pendingStartPosition = 0;
        m_playerView->setLoading(false);
        m_playerView->setError(error);
        showToast(error, QStringLiteral("error"));
    });

    connect(m_plugins, &PluginManager::toast, this, [this](const QString &message) {
        showToast(message);
    });

    connect(m_plugins, &PluginManager::currentChannelChanged, this, [this] {
        const QVariantMap channel = currentChannel();
        const QString key = channel.value(QStringLiteral("key")).toString();

        m_sidebar->setCurrentKey(key);
        m_playerView->setChannel(channel);
        m_pipWindow->setChannel(channel);
        m_tray->setChannelName(channel.value(QStringLiteral("name")).toString());

        if (!key.isEmpty())
            m_settings->setLastChannelKey(key);

        setDiscoverVisible(key.isEmpty());
        updateHeader();
        updateWindowTitle();
    });

    connect(m_plugins, &PluginManager::channelsChanged, this, [this] {
        m_sidebar->setChannels(m_plugins->channels());
        m_discover->setChannels(m_plugins->channels());
        if (!m_autoPlayAttempted && !m_plugins->channels().isEmpty())
            autoplayLastChannel();
    });

    connect(m_plugins, &PluginManager::pluginsChanged, this, [this] {
        m_sidebar->refreshPluginSummary();
    });

    connect(m_pip, &PipController::activeChanged, this, [this] {
        const bool active = m_pip->isActive();
        updateVideoOutput();
        updateTray();
        m_playerView->setPipActive(active);

        if (active) {
            m_pipWindow->placeOnScreen();
            m_pipWindow->show();
            m_pipWindow->raise();
            hideToTray();
        } else if (!m_quitting) {
            restoreMainWindow();
        } else {
            m_pipWindow->hide();
        }
    });
}

void MainWindow::installShortcuts()
{
    auto addShortcut = [this](const QKeySequence &sequence, auto handler) {
        auto *shortcut = new QShortcut(sequence, this);
        shortcut->setContext(Qt::WindowShortcut);
        connect(shortcut, &QShortcut::activated, this, handler);
    };

    addShortcut(QKeySequence(Qt::Key_Space), [this] {
        if (!m_topBar->searchHasFocus() && !settingsVisible())
            togglePlayback();
    });
    addShortcut(QKeySequence(Qt::Key_P), [this] {
        if (!m_topBar->searchHasFocus() && !settingsVisible())
            togglePip();
    });
    addShortcut(QKeySequence(Qt::Key_F), [this] {
        if (!m_topBar->searchHasFocus() && !settingsVisible())
            toggleFullscreen();
    });
    addShortcut(QKeySequence(Qt::Key_M), [this] {
        if (!m_topBar->searchHasFocus() && !settingsVisible())
            toggleMute();
    });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+R")), [this] {
        if (!settingsVisible())
            m_plugins->reloadPlugins();
    });
    addShortcut(QKeySequence(Qt::Key_Escape), [this] {
        if (m_fullscreen)
            exitFullscreen();
        else if (m_pip->isActive())
            leavePip();
    });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+Q")), [this] { close(); });
}

QVariantMap MainWindow::currentChannel() const
{
    return m_plugins->currentChannel();
}

QString MainWindow::currentChannelKey() const
{
    return currentChannel().value(QStringLiteral("key")).toString();
}

void MainWindow::playChannel(const QVariantMap &channel)
{
    const QString key = channel.value(QStringLiteral("key")).toString();
    if (key.isEmpty())
        return;
    setDiscoverVisible(false);
    m_plugins->playByKey(key);
}

void MainWindow::setDiscoverVisible(bool visible)
{
    m_discoverVisible = visible;
    m_stack->setCurrentWidget(visible ? static_cast<QWidget *>(m_discover)
                                      : static_cast<QWidget *>(m_playerView));
    m_sidebar->setDiscoverActive(visible);
    updateHeader();
}

void MainWindow::updateHeader()
{
    m_topBar->setDiscoverMode(m_discoverVisible);

    if (m_discoverVisible) {
        m_topBar->setTitle(QStringLiteral("Descubrir"));
        m_topBar->setSubtitle(QStringLiteral("Televisión española en directo"));
        return;
    }

    const QVariantMap channel = currentChannel();
    const QString name = channel.value(QStringLiteral("name")).toString();
    const QString plugin = channel.value(QStringLiteral("pluginName")).toString();

    m_topBar->setTitle(name.isEmpty() ? QStringLiteral("En directo") : name);
    m_topBar->setSubtitle(plugin.isEmpty() ? QStringLiteral("Señal en directo")
                                           : QStringLiteral("En directo · ") + plugin);
}

void MainWindow::updateWindowTitle()
{
    const QString name = currentChannel().value(QStringLiteral("name")).toString();
    setWindowTitle(name.isEmpty() ? QStringLiteral("QSpanishTV")
                                  : name + QStringLiteral(" · QSpanishTV"));
}

void MainWindow::togglePlayback()
{
    if (m_player->source().isEmpty()) {
        if (!currentChannelKey().isEmpty())
            m_plugins->retry();
        return;
    }
    if (m_player->playbackState() == QMediaPlayer::PlayingState)
        m_player->pause();
    else
        m_player->play();
}

void MainWindow::toggleMute()
{
    if (m_audio)
        m_audio->setMuted(!m_audio->isMuted());
}

void MainWindow::togglePip()
{
    if (m_pip->isActive())
        leavePip();
    else
        enterPip();
}

void MainWindow::enterPip()
{
    if (m_pip->isActive())
        return;

    if (m_discoverVisible || currentChannelKey().isEmpty() || m_player->source().isEmpty()) {
        showToast(QStringLiteral("Selecciona un canal y espera a que empiece la emisión."));
        return;
    }

    m_autoPipPending = false;
    if (m_fullscreen)
        exitFullscreen();
    m_pip->enter();
}

void MainWindow::leavePip()
{
    m_autoPipPending = false;
    if (m_pip->isActive())
        m_pip->leave();
}

void MainWindow::restoreMainWindow()
{
    m_autoPipPending = false;
    if (m_pip->isActive())
        m_pip->leave();
    m_pipWindow->hide();
    showNormal();
    raise();
    activateWindow();
}

void MainWindow::hideToTray()
{
    if (!isVisible())
        return;
    if (settingsVisible())
        m_settingsDialog->hide();
    hide();
}

void MainWindow::enterFullscreen()
{
    if (m_fullscreen || m_discoverVisible)
        return;
    if (m_pip->isActive())
        leavePip();
    m_fullscreen = true;
    m_sidebar->hide();
    m_topBar->hide();
    m_playerView->setImmersive(true);
    showFullScreen();
}

void MainWindow::exitFullscreen()
{
    if (!m_fullscreen)
        return;
    m_fullscreen = false;
    m_sidebar->show();
    m_topBar->show();
    m_playerView->setImmersive(false);
    showNormal();
    activateWindow();
}

void MainWindow::toggleFullscreen()
{
    if (m_fullscreen)
        exitFullscreen();
    else
        enterFullscreen();
}

void MainWindow::updateVideoOutput()
{
    if (!m_player)
        return;
    m_player->setVideoSink(m_pip->isActive() ? m_pipWindow->videoSink()
                                             : m_playerView->videoSink());
}

void MainWindow::openChannelWebsite()
{
    const QString url = currentChannel().value(QStringLiteral("website")).toString();
    if (!url.isEmpty())
        QDesktopServices::openUrl(QUrl(url));
}

void MainWindow::openSettings()
{
    if (!m_settingsDialog)
        m_settingsDialog = new SettingsDialog(m_plugins, m_pip, m_settings, this);
    m_settingsDialog->refresh();
    m_settingsDialog->show();
    m_settingsDialog->raise();
    m_settingsDialog->activateWindow();
}

void MainWindow::autoplayLastChannel()
{
    if (m_autoPlayAttempted)
        return;
    m_autoPlayAttempted = true;

    if (!m_settings->startWithLastChannel() || !m_settings->hasLastChannel())
        return;

    const QString lastKey = m_settings->lastChannelKey();
    for (const QVariant &entry : m_plugins->channels()) {
        if (entry.toMap().value(QStringLiteral("key")).toString() == lastKey) {
            m_plugins->playByKey(lastKey);
            return;
        }
    }
}

void MainWindow::applyPendingStartPosition()
{
    if (m_pendingStartPosition <= 0 || !m_player->isSeekable())
        return;

    switch (m_player->mediaStatus()) {
    case QMediaPlayer::LoadedMedia:
    case QMediaPlayer::BufferingMedia:
    case QMediaPlayer::BufferedMedia:
    case QMediaPlayer::StalledMedia:
        break;
    default:
        return;
    }

    const qint64 target = m_pendingStartPosition;
    m_pendingStartPosition = 0;
    m_player->setPosition(target);
}

void MainWindow::tryEnterAutoPip()
{
    if (!m_autoPipPending || m_pip->isActive() || !m_player->hasVideo())
        return;
    m_autoPipPending = false;
    enterPip();
}

void MainWindow::showToast(const QString &message, const QString &tone)
{
    if (message.isEmpty())
        return;

    Toast::Tone toastTone = Toast::Tone::Info;
    if (tone == QStringLiteral("error"))
        toastTone = Toast::Tone::Error;
    else if (tone == QStringLiteral("success"))
        toastTone = Toast::Tone::Success;

    m_toast->showMessage(message, toastTone);
    m_toast->move((width() - m_toast->width()) / 2,
                  height() - m_toast->height() - 26);
    m_toast->raise();
}

void MainWindow::updateTray()
{
    if (!m_tray)
        return;
    m_tray->setPipActive(m_pip->isActive());
    m_tray->setChannelName(currentChannel().value(QStringLiteral("name")).toString());
}

bool MainWindow::settingsVisible() const
{
    return m_settingsDialog && m_settingsDialog->isVisible();
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_toast) {
        m_toast->move((width() - m_toast->width()) / 2,
                      height() - m_toast->height() - 26);
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_quitting = true;
    m_autoPipPending = false;
    if (m_pip->isActive())
        m_pip->leave();
    m_pipWindow->hide();
    if (m_player)
        m_player->stop();
    event->accept();
    QCoreApplication::quit();
}
