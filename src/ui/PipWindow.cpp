#include "ui/PipWindow.h"

#include "ui/ChannelBadge.h"
#include "ui/IconButton.h"
#include "ui/IconWidget.h"
#include "ui/Spinner.h"
#include "ui/Theme.h"
#include "ui/VideoSurface.h"
#include "ui/VolumeSlider.h"

#include <QAudioOutput>
#include <QCursor>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QMediaMetaData>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QSizeGrip>
#include <QTimer>
#include <QVBoxLayout>
#include <QVideoSink>
#include <QWindow>

#include <functional>

namespace {
QLabel *pipLabel(const QString &text, int pixelSize, const QColor &color,
                 int weight = QFont::Normal)
{
    auto *label = new QLabel(text);
    label->setFont(Theme::font(pixelSize, weight));
    label->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
                             .arg(color.name(QColor::HexArgb)));
    return label;
}

class PipGradientBar final : public QWidget
{
public:
    explicit PipGradientBar(bool bottom, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_bottom(bottom)
    {
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        QLinearGradient gradient(0, 0, 0, height());
        if (m_bottom) {
            gradient.setColorAt(0.0, QColor(0, 0, 0, 0));
            gradient.setColorAt(0.45, QColor(0, 0, 0, 138));
            gradient.setColorAt(1.0, QColor(0, 0, 0, 224));
        } else {
            gradient.setColorAt(0.0, QColor(0, 0, 0, 179));
            gradient.setColorAt(1.0, QColor(0, 0, 0, 0));
        }
        painter.fillRect(rect(), gradient);
    }

private:
    bool m_bottom = true;
};

class PipClickCatcher final : public QWidget
{
public:
    explicit PipClickCatcher(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setMouseTracking(true);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_NoSystemBackground, true);
    }

    std::function<void()> onClick;
    std::function<void()> onDoubleClick;
    std::function<void()> onActivity;

protected:
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            if (m_double) {
                m_double = false;
            } else if (onClick) {
                onClick();
            }
        }
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            m_double = true;
            if (onDoubleClick)
                onDoubleClick();
        }
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (onActivity)
            onActivity();
        QWidget::mouseMoveEvent(event);
    }

    void enterEvent(QEnterEvent *event) override
    {
        if (onActivity)
            onActivity();
        QWidget::enterEvent(event);
    }

private:
    bool m_double = false;
};
} // namespace

PipWindow::PipWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setWindowTitle(QStringLiteral("Picture-in-Picture · QSpanishTV"));
    setMinimumSize(260, 146);
    resize(500, 281);
    setObjectName(QStringLiteral("pipRoot"));
    setStyleSheet(QStringLiteral("QWidget#pipRoot { background: #101214; }"));

    m_video = new VideoSurface(this);
    m_video->installEventFilter(this);

    auto *catcher = new PipClickCatcher(this);
    catcher->onClick = [this] { togglePlayback(); };
    catcher->onDoubleClick = [this] { emit restoreRequested(); };
    catcher->onActivity = [this] { showControls(); };
    catcher->installEventFilter(this);
    m_clickCatcher = catcher;

    m_placeholder = buildPlaceholder();
    m_topBar = buildTopBar();
    m_bottomBar = buildBottomBar();

    m_spinner = new Spinner(28, this);
    m_spinner->hide();

    auto *grip = new QSizeGrip(this);
    grip->setFixedSize(16, 16);
    m_grip = grip;
    grip->raise();

    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(2600);
    connect(m_hideTimer, &QTimer::timeout, this, [this] {
        if (m_playing && !underMouse()) {
            m_showControls = false;
            refreshState();
        }
    });

    refreshState();
}

QVideoSink *PipWindow::videoSink() const
{
    return m_video ? m_video->videoSink() : nullptr;
}

QWidget *PipWindow::buildTopBar()
{
    auto *bar = new PipGradientBar(false, this);
    bar->installEventFilter(this);
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(10, 0, 10, 0);
    layout->setSpacing(8);

    m_dragHandle = new QFrame;
    m_dragHandle->setFixedSize(24, 24);
    m_dragHandle->setStyleSheet(QStringLiteral(
        "QFrame { background: rgba(0, 0, 0, 71); border-radius: 4px; }"));
    auto *dragLayout = new QVBoxLayout(m_dragHandle);
    dragLayout->setContentsMargins(0, 0, 0, 0);
    dragLayout->addWidget(new IconWidget(QStringLiteral("drag"), QColor(255, 255, 255, 184),
                                         14),
                          0, Qt::AlignCenter);
    m_dragHandle->installEventFilter(this);
    layout->addWidget(m_dragHandle, 0, Qt::AlignVCenter);

    m_topBadge = new ChannelBadge(28);
    layout->addWidget(m_topBadge, 0, Qt::AlignVCenter);

    auto *texts = new QVBoxLayout;
    texts->setSpacing(1);
    m_nameLabel = pipLabel(QStringLiteral("QSpanishTV"), 12, Qt::white, QFont::DemiBold);
    m_programLabel = pipLabel(QStringLiteral("En directo"), 9, QColor(255, 255, 255, 170));
    texts->addWidget(m_nameLabel);
    texts->addWidget(m_programLabel);
    layout->addLayout(texts, 1);

    auto *restore = new IconButton(QStringLiteral("restore"),
                                   QStringLiteral("Volver a la ventana principal"), true);
    restore->setIconColor(Qt::white);
    connect(restore, &QAbstractButton::clicked, this, &PipWindow::restoreRequested);
    layout->addWidget(restore, 0, Qt::AlignVCenter);

    auto *close = new IconButton(QStringLiteral("close"), QStringLiteral("Cerrar PiP"), true);
    close->setIconColor(Qt::white);
    connect(close, &QAbstractButton::clicked, this, &PipWindow::closeRequested);
    layout->addWidget(close, 0, Qt::AlignVCenter);

    bar->raise();
    return bar;
}

QWidget *PipWindow::buildBottomBar()
{
    auto *bar = new PipGradientBar(true, this);
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(10, 0, 10, 0);
    layout->setSpacing(4);

    m_playButton = new IconButton(QStringLiteral("play"), QStringLiteral("Reproducir"), true);
    m_playButton->setIconColor(Qt::white);
    connect(m_playButton, &QAbstractButton::clicked, this, [this] { togglePlayback(); });
    layout->addWidget(m_playButton, 0, Qt::AlignVCenter);

    m_muteButton = new IconButton(QStringLiteral("volume"), QStringLiteral("Silenciar"), true);
    m_muteButton->setIconColor(Qt::white);
    connect(m_muteButton, &QAbstractButton::clicked, this, [this] {
        if (m_audio)
            m_audio->setMuted(!m_audio->isMuted());
    });
    layout->addWidget(m_muteButton, 0, Qt::AlignVCenter);

    m_volume = new VolumeSlider;
    m_volume->setFixedWidth(74);
    connect(m_volume, &VolumeSlider::volumeChanged, this, [this](qreal value) {
        if (!m_audio || m_syncingVolume)
            return;
        m_audio->setVolume(value);
        if (value > 0)
            m_audio->setMuted(false);
    });
    layout->addWidget(m_volume, 0, Qt::AlignVCenter);

    layout->addStretch(1);

    auto *status = new QFrame;
    status->setFixedHeight(20);
    status->setStyleSheet(QStringLiteral(
        "QFrame { background: rgba(0, 0, 0, 82); border: none; border-radius: 4px; }"));
    auto *statusLayout = new QHBoxLayout(status);
    statusLayout->setContentsMargins(8, 0, 8, 0);
    m_statusLabel = new QLabel;
    m_statusLabel->setFont(Theme::font(8, QFont::DemiBold));
    m_statusLabel->setTextFormat(Qt::RichText);
    statusLayout->addWidget(m_statusLabel);
    layout->addWidget(status, 0, Qt::AlignVCenter);

    bar->raise();
    return bar;
}

QWidget *PipWindow::buildPlaceholder()
{
    auto *placeholder = new QWidget(this);
    placeholder->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    auto *layout = new QHBoxLayout(placeholder);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);
    m_placeholderBadge = new ChannelBadge(34);
    layout->addWidget(m_placeholderBadge, 0, Qt::AlignVCenter);
    m_placeholderLabel = pipLabel(QStringLiteral("QSpanishTV"), 13, Theme::TextSecondary,
                                  QFont::Medium);
    layout->addWidget(m_placeholderLabel, 0, Qt::AlignVCenter);
    placeholder->raise();
    return placeholder;
}

void PipWindow::setPlayer(QMediaPlayer *player)
{
    m_player = player;
    if (!m_player)
        return;
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this] { refreshState(); });
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this] { refreshState(); });
    connect(m_player, &QMediaPlayer::hasVideoChanged, this, [this] { refreshState(); });
    connect(m_player, &QMediaPlayer::metaDataChanged, this, [this] { refreshState(); });
    refreshState();
}

void PipWindow::setAudioOutput(QAudioOutput *output)
{
    if (m_audio == output)
        return;
    m_audio = output;
    if (!m_audio)
        return;
    connect(m_audio, &QAudioOutput::volumeChanged, this, [this](qreal volume) {
        if (!m_volume)
            return;
        m_syncingVolume = true;
        m_volume->setVolume(volume);
        m_syncingVolume = false;
    });
    connect(m_audio, &QAudioOutput::mutedChanged, this, [this] { refreshState(); });
    if (m_volume)
        m_volume->setVolume(m_audio->volume());
    refreshState();
}

void PipWindow::setChannel(const QVariantMap &channel)
{
    if (m_channel == channel)
        return;
    m_channel = channel;
    refreshState();
}

void PipWindow::placeOnScreen()
{
    if (m_placed)
        return;

    QScreen *target = QGuiApplication::screenAt(QCursor::pos());
    if (!target)
        target = screen();
    if (!target)
        return;

    const QRect available = target->availableGeometry();
    const int margin = 32;
    move(available.x() + available.width() - width() - margin,
         available.y() + available.height() - height() - 74);
    m_placed = true;
}

void PipWindow::togglePlayback()
{
    if (!m_player)
        return;
    if (m_player->playbackState() == QMediaPlayer::PlayingState)
        m_player->pause();
    else
        m_player->play();
}

void PipWindow::showControls()
{
    if (!m_showControls) {
        m_showControls = true;
        refreshState();
    }
    scheduleHide();
}

void PipWindow::scheduleHide()
{
    if (m_playing && !m_busy)
        m_hideTimer->start();
    else
        m_hideTimer->stop();
}

void PipWindow::refreshState()
{
    const QMediaPlayer::MediaStatus status = m_player ? m_player->mediaStatus()
                                                      : QMediaPlayer::NoMedia;
    m_busy = status == QMediaPlayer::LoadingMedia || status == QMediaPlayer::BufferingMedia
        || status == QMediaPlayer::StalledMedia;
    m_playing = m_player && m_player->playbackState() == QMediaPlayer::PlayingState;
    m_hasVideo = m_player && m_player->hasVideo() && !m_busy;

    const QString name = m_channel.value(QStringLiteral("name")).toString();
    const QString displayName = name.isEmpty() ? QStringLiteral("QSpanishTV") : name;

    QString program = m_player ? m_player->metaData().value(QMediaMetaData::Title).toString()
                               : QString();
    if (program.isEmpty())
        program = QStringLiteral("En directo");

    m_nameLabel->setText(displayName);
    m_programLabel->setText(program);
    m_placeholderLabel->setText(displayName);
    m_topBadge->setChannel(m_channel);
    m_placeholderBadge->setChannel(m_channel);

    m_playButton->setIconName(m_playing ? QStringLiteral("pause") : QStringLiteral("play"));
    m_playButton->setToolTip(m_playing ? QStringLiteral("Pausar")
                                       : QStringLiteral("Reproducir"));

    const bool muted = m_audio && m_audio->isMuted();
    m_muteButton->setIconName(muted ? QStringLiteral("volume-muted") : QStringLiteral("volume"));
    m_muteButton->setToolTip(muted ? QStringLiteral("Activar sonido")
                                   : QStringLiteral("Silenciar"));

    const QColor statusColor = m_busy ? Theme::Yellow : Theme::Green;
    m_statusLabel->setText(
        QStringLiteral("<span style=\"color:%1;\">●</span> <span style=\"color:%1;\">%2</span>")
            .arg(statusColor.name(),
                 m_busy ? QStringLiteral("CARGANDO") : QStringLiteral("EN DIRECTO")));

    m_placeholder->setVisible(!m_hasVideo && !m_busy);
    m_spinner->setVisible(m_busy);
    m_spinner->setRunning(m_busy);

    m_showControls = m_showControls || !m_playing || m_busy || underMouse();
    m_topBar->setVisible(m_showControls);
    m_bottomBar->setVisible(m_showControls);

    layoutOverlays();
}

void PipWindow::layoutOverlays()
{
    m_video->setGeometry(rect());
    m_clickCatcher->setGeometry(rect());

    m_topBar->setGeometry(10, 10, qMax(0, width() - 20), 34);
    m_bottomBar->setGeometry(10, height() - 50, qMax(0, width() - 20), 40);

    m_placeholder->adjustSize();
    m_placeholder->move((width() - m_placeholder->width()) / 2,
                        (height() - m_placeholder->height()) / 2);

    m_spinner->move((width() - m_spinner->width()) / 2,
                    (height() - m_spinner->height()) / 2);

    m_topBar->raise();
    m_bottomBar->raise();
    m_placeholder->raise();
    m_spinner->raise();
    if (m_grip) {
        m_grip->move(width() - m_grip->width(), height() - m_grip->height());
        m_grip->raise();
    }
}

void PipWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    layoutOverlays();
}

bool PipWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_dragHandle || watched == m_topBar) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() == Qt::LeftButton && windowHandle())
                windowHandle()->startSystemMove();
        } else if (event->type() == QEvent::MouseButtonDblClick) {
            emit restoreRequested();
        }
    }

    if (watched == m_video || watched == m_clickCatcher) {
        if (event->type() == QEvent::Enter || event->type() == QEvent::MouseMove) {
            showControls();
        } else if (event->type() == QEvent::Leave) {
            scheduleHide();
        }
    }

    return QWidget::eventFilter(watched, event);
}

void PipWindow::closeEvent(QCloseEvent *event)
{
    event->ignore();
    emit closeRequested();
}
