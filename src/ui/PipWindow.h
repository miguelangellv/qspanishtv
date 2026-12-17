#pragma once

#include <QMediaPlayer>
#include <QVariantMap>
#include <QWidget>

class ChannelBadge;
class IconButton;
class QAudioOutput;
class QLabel;
class QTimer;
class QSizeGrip;
class QVideoSink;
class Spinner;
class VideoSurface;
class VolumeSlider;

/** Ventana flotante Picture-in-Picture. */
class PipWindow final : public QWidget
{
    Q_OBJECT

public:
    explicit PipWindow(QWidget *parent = nullptr);

    void setPlayer(QMediaPlayer *player);
    void setAudioOutput(QAudioOutput *output);
    void setChannel(const QVariantMap &channel);

    QVideoSink *videoSink() const;
    void placeOnScreen();

signals:
    void restoreRequested();
    void closeRequested();

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QWidget *buildTopBar();
    QWidget *buildBottomBar();
    QWidget *buildPlaceholder();
    void layoutOverlays();
    void refreshState();
    void togglePlayback();
    void showControls();
    void scheduleHide();

    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audio = nullptr;
    QVariantMap m_channel;

    VideoSurface *m_video = nullptr;
    QWidget *m_clickCatcher = nullptr;
    QWidget *m_topBar = nullptr;
    QWidget *m_bottomBar = nullptr;
    QWidget *m_placeholder = nullptr;
    QWidget *m_dragHandle = nullptr;

    ChannelBadge *m_topBadge = nullptr;
    QLabel *m_nameLabel = nullptr;
    QLabel *m_programLabel = nullptr;
    IconButton *m_playButton = nullptr;
    IconButton *m_muteButton = nullptr;
    VolumeSlider *m_volume = nullptr;
    QLabel *m_statusLabel = nullptr;
    ChannelBadge *m_placeholderBadge = nullptr;
    QLabel *m_placeholderLabel = nullptr;
    Spinner *m_spinner = nullptr;
    QSizeGrip *m_grip = nullptr;

    QTimer *m_hideTimer = nullptr;
    bool m_playing = false;
    bool m_busy = false;
    bool m_hasVideo = false;
    bool m_showControls = true;
    bool m_placed = false;
    bool m_syncingVolume = false;
};
