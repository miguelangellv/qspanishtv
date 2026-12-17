#pragma once

#include <QMediaPlayer>
#include <QVariantMap>
#include <QWidget>

class ChannelBadge;
class IconButton;
class PillButton;
class QAudioOutput;
class QLabel;
class QTimer;
class QVBoxLayout;
class QVideoSink;
class Spinner;
class VideoSurface;
class VolumeSlider;

/** Reproductor principal: vídeo, controles superpuestos y ficha del canal. */
class PlayerView final : public QWidget
{
    Q_OBJECT

public:
    explicit PlayerView(QWidget *parent = nullptr);

    void setPlayer(QMediaPlayer *player);
    void setAudioOutput(QAudioOutput *output);
    void setChannel(const QVariantMap &channel);
    void setStream(const QVariantMap &stream);
    void setLoading(bool loading);
    void setError(const QString &error);
    void setPipActive(bool active);
    void setImmersive(bool immersive);

    QVideoSink *videoSink() const;

signals:
    void togglePip();
    void toggleFullscreen();
    void retryRequested();
    void openWebsiteRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    QWidget *buildTopOverlay();
    QWidget *buildBottomOverlay();
    QWidget *buildBusyOverlay();
    QWidget *buildErrorOverlay();
    QWidget *buildPipMessage();
    QWidget *buildInfoCard();
    void layoutOverlays();
    void refreshState();
    void updateChannelLabels();
    void togglePlayback();

    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audio = nullptr;
    QVariantMap m_channel;
    QVariantMap m_stream;
    QString m_error;

    QWidget *m_frame = nullptr;
    QVBoxLayout *m_rootLayout = nullptr;
    VideoSurface *m_video = nullptr;
    QWidget *m_clickCatcher = nullptr;
    QWidget *m_topOverlay = nullptr;
    QWidget *m_bottomOverlay = nullptr;
    QWidget *m_busyOverlay = nullptr;
    QWidget *m_errorOverlay = nullptr;
    QWidget *m_pipMessage = nullptr;
    QWidget *m_infoCard = nullptr;

    ChannelBadge *m_topBadge = nullptr;
    QLabel *m_topName = nullptr;
    QLabel *m_topProgram = nullptr;
    IconButton *m_topPip = nullptr;
    IconButton *m_topFullscreen = nullptr;
    QWidget *m_livePill = nullptr;

    Spinner *m_spinner = nullptr;
    QLabel *m_busyLabel = nullptr;
    QLabel *m_errorLabel = nullptr;
    PillButton *m_retryButton = nullptr;
    PillButton *m_websiteButton = nullptr;

    IconButton *m_playButton = nullptr;
    IconButton *m_muteButton = nullptr;
    VolumeSlider *m_volume = nullptr;
    QWidget *m_statusPill = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_pluginLabel = nullptr;
    IconButton *m_bottomPip = nullptr;
    IconButton *m_bottomFullscreen = nullptr;

    ChannelBadge *m_infoBadge = nullptr;
    QLabel *m_infoName = nullptr;
    QLabel *m_infoProgram = nullptr;
    QLabel *m_infoDescription = nullptr;
    PillButton *m_infoPip = nullptr;

    QTimer *m_hideTimer = nullptr;
    bool m_loading = false;
    bool m_busy = false;
    bool m_playing = false;
    bool m_hasVideo = false;
    bool m_pipActive = false;
    bool m_immersive = false;
    bool m_controlsVisible = true;
    bool m_hasError = false;
    bool m_syncingVolume = false;
};
