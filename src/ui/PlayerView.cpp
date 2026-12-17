#include "ui/PlayerView.h"

#include "ui/ChannelBadge.h"
#include "ui/IconButton.h"
#include "ui/IconWidget.h"
#include "ui/PillButton.h"
#include "ui/Spinner.h"
#include "ui/Theme.h"
#include "ui/VideoSurface.h"
#include "ui/VolumeSlider.h"

#include <QAudioOutput>
#include <QEvent>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QMediaMetaData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QTimer>
#include <QVBoxLayout>
#include <QVideoSink>

#include <functional>

namespace {
QLabel *overlayLabel(const QString &text, int pixelSize, const QColor &color,
                     int weight = QFont::Normal)
{
    auto *label = new QLabel(text);
    label->setFont(Theme::font(pixelSize, weight));
    label->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
                             .arg(color.name(QColor::HexArgb)));
    return label;
}

/** Marco redondeado del vídeo. */
class VideoFrame final : public QWidget
{
public:
    using QWidget::QWidget;

    bool immersive = false;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.fillRect(rect(), Qt::black);
        painter.setPen(QPen(Theme::BorderSoft, 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5),
                                immersive ? 0 : Theme::Radius, immersive ? 0 : Theme::Radius);
    }
};

/** Barra con degradado para los controles sobre el vídeo. */
class GradientBar final : public QWidget
{
public:
    explicit GradientBar(bool bottom, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_bottom(bottom)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, false);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        QLinearGradient gradient(0, 0, 0, height());
        if (m_bottom) {
            gradient.setColorAt(0.0, QColor(0, 0, 0, 0));
            gradient.setColorAt(0.55, QColor(0, 0, 0, 138));
            gradient.setColorAt(1.0, QColor(0, 0, 0, 230));
        } else {
            gradient.setColorAt(0.0, QColor(0, 0, 0, 179));
            gradient.setColorAt(1.0, QColor(0, 0, 0, 0));
        }
        painter.fillRect(rect(), gradient);
    }

private:
    bool m_bottom = true;
};

/** Zona transparente que captura clics y movimientos sobre el vídeo. */
class ClickCatcher final : public QWidget
{
public:
    explicit ClickCatcher(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setMouseTracking(true);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_NoSystemBackground, true);
    }

    std::function<void()> onClick;
    std::function<void()> onActivity;

protected:
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && onClick)
            onClick();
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
};
} // namespace

PlayerView::PlayerView(QWidget *parent)
    : QWidget(parent)
{
    m_rootLayout = new QVBoxLayout(this);
    m_rootLayout->setContentsMargins(0, 0, 0, 18);
    m_rootLayout->setSpacing(18);

    auto *frame = new VideoFrame;
    m_frame = frame;
    m_frame->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_frame->setMinimumHeight(300);
    m_frame->installEventFilter(this);
    m_rootLayout->addWidget(m_frame, 1);

    m_video = new VideoSurface(m_frame);
    m_video->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_video->installEventFilter(this);

    auto *catcher = new ClickCatcher(m_frame);
    catcher->onActivity = [this] {
        if (!m_controlsVisible) {
            m_controlsVisible = true;
            refreshState();
        }
        if (m_immersive)
            m_hideTimer->start();
    };
    catcher->onClick = [this] {
        if (m_busy || m_hasError || m_pipActive)
            return;
        if (m_immersive && m_controlsVisible) {
            m_controlsVisible = false;
            refreshState();
            return;
        }
        togglePlayback();
    };
    m_clickCatcher = catcher;
    m_clickCatcher->installEventFilter(this);

    m_topOverlay = buildTopOverlay();
    m_busyOverlay = buildBusyOverlay();
    m_errorOverlay = buildErrorOverlay();
    m_pipMessage = buildPipMessage();
    m_bottomOverlay = buildBottomOverlay();

    m_infoCard = buildInfoCard();
    m_rootLayout->addWidget(m_infoCard);

    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(2600);
    connect(m_hideTimer, &QTimer::timeout, this, [this] {
        if (m_immersive && !m_frame->underMouse()) {
            m_controlsVisible = false;
            refreshState();
        }
    });

    refreshState();
}

QVideoSink *PlayerView::videoSink() const
{
    return m_video ? m_video->videoSink() : nullptr;
}

QWidget *PlayerView::buildTopOverlay()
{
    auto *overlay = new GradientBar(false, m_frame);
    auto *layout = new QHBoxLayout(overlay);
    layout->setContentsMargins(16, 8, 16, 8);
    layout->setSpacing(10);

    m_topBadge = new ChannelBadge(40);
    layout->addWidget(m_topBadge, 0, Qt::AlignVCenter);

    auto *texts = new QVBoxLayout;
    texts->setSpacing(1);
    m_topName = overlayLabel(QStringLiteral("Canal"), 16, QColor(Qt::white), QFont::DemiBold);
    m_topProgram = overlayLabel(QStringLiteral("Señal en directo"), 11,
                                QColor(255, 255, 255, 184));
    texts->addWidget(m_topName);
    texts->addWidget(m_topProgram);
    layout->addLayout(texts, 1);

    auto *live = new QFrame;
    live->setFixedHeight(24);
    live->setStyleSheet(QStringLiteral(
        "QFrame { background: rgba(0, 0, 0, 92); border: 1px solid rgba(255, 255, 255, 46); "
        "border-radius: 4px; }"));
    auto *liveLayout = new QHBoxLayout(live);
    liveLayout->setContentsMargins(9, 0, 9, 0);
    liveLayout->setSpacing(6);
    auto *dot = new QLabel(QStringLiteral("●"));
    dot->setFont(Theme::font(7));
    dot->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
                           .arg(Theme::Green.name()));
    liveLayout->addWidget(dot, 0, Qt::AlignVCenter);
    auto *liveText = new QLabel(QStringLiteral("EN DIRECTO"));
    liveText->setFont(Theme::font(9, QFont::DemiBold));
    liveText->setStyleSheet(QStringLiteral("color: white; background: transparent;"));
    liveLayout->addWidget(liveText, 0, Qt::AlignVCenter);
    m_livePill = live;
    layout->addWidget(live, 0, Qt::AlignVCenter);

    m_topPip = new IconButton(QStringLiteral("pip"), QStringLiteral("Ventana PiP (P)"));
    m_topPip->setIconColor(Qt::white);
    connect(m_topPip, &QAbstractButton::clicked, this, &PlayerView::togglePip);
    layout->addWidget(m_topPip, 0, Qt::AlignVCenter);

    m_topFullscreen = new IconButton(QStringLiteral("fullscreen"),
                                     QStringLiteral("Pantalla completa (F)"));
    m_topFullscreen->setIconColor(Qt::white);
    connect(m_topFullscreen, &QAbstractButton::clicked, this, &PlayerView::toggleFullscreen);
    layout->addWidget(m_topFullscreen, 0, Qt::AlignVCenter);

    overlay->raise();
    return overlay;
}

QWidget *PlayerView::buildBottomOverlay()
{
    auto *overlay = new GradientBar(true, m_frame);
    auto *layout = new QHBoxLayout(overlay);
    layout->setContentsMargins(16, 0, 16, 0);
    layout->setSpacing(6);

    m_playButton = new IconButton(QStringLiteral("play"), QStringLiteral("Reproducir (Espacio)"));
    m_playButton->setIconColor(Qt::white);
    connect(m_playButton, &QAbstractButton::clicked, this, [this] { togglePlayback(); });
    layout->addWidget(m_playButton, 0, Qt::AlignVCenter);

    m_muteButton = new IconButton(QStringLiteral("volume"), QStringLiteral("Silenciar (M)"));
    m_muteButton->setIconColor(Qt::white);
    connect(m_muteButton, &QAbstractButton::clicked, this, [this] {
        if (m_audio)
            m_audio->setMuted(!m_audio->isMuted());
    });
    layout->addWidget(m_muteButton, 0, Qt::AlignVCenter);

    m_volume = new VolumeSlider;
    m_volume->setFixedWidth(92);
    connect(m_volume, &VolumeSlider::volumeChanged, this, [this](qreal value) {
        if (!m_audio || m_syncingVolume)
            return;
        m_audio->setVolume(value);
        if (value > 0)
            m_audio->setMuted(false);
    });
    layout->addWidget(m_volume, 0, Qt::AlignVCenter);

    layout->addSpacing(8);

    auto *status = new QFrame;
    status->setFixedHeight(22);
    status->setStyleSheet(QStringLiteral(
        "QFrame { background: rgba(0, 0, 0, 82); border: none; border-radius: 4px; }"));
    auto *statusLayout = new QHBoxLayout(status);
    statusLayout->setContentsMargins(9, 0, 9, 0);
    m_statusLabel = new QLabel;
    m_statusLabel->setFont(Theme::font(9, QFont::DemiBold));
    m_statusLabel->setTextFormat(Qt::RichText);
    statusLayout->addWidget(m_statusLabel);
    m_statusPill = status;
    layout->addWidget(status, 0, Qt::AlignVCenter);

    layout->addStretch(1);

    m_pluginLabel = overlayLabel(QString(), 10, QColor(255, 255, 255, 138));
    layout->addWidget(m_pluginLabel, 0, Qt::AlignVCenter);

    m_bottomPip = new IconButton(QStringLiteral("pip"), QStringLiteral("Ventana PiP (P)"));
    m_bottomPip->setIconColor(Qt::white);
    connect(m_bottomPip, &QAbstractButton::clicked, this, &PlayerView::togglePip);
    layout->addWidget(m_bottomPip, 0, Qt::AlignVCenter);

    m_bottomFullscreen = new IconButton(QStringLiteral("fullscreen"),
                                        QStringLiteral("Pantalla completa (F)"));
    m_bottomFullscreen->setIconColor(Qt::white);
    connect(m_bottomFullscreen, &QAbstractButton::clicked, this,
            &PlayerView::toggleFullscreen);
    layout->addWidget(m_bottomFullscreen, 0, Qt::AlignVCenter);

    overlay->raise();
    return overlay;
}

QWidget *PlayerView::buildBusyOverlay()
{
    auto *overlay = new QWidget(m_frame);
    overlay->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    auto *layout = new QVBoxLayout(overlay);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    m_spinner = new Spinner(38);
    layout->addWidget(m_spinner, 0, Qt::AlignHCenter);
    m_busyLabel = overlayLabel(QStringLiteral("Cargando vídeo…"), 13,
                               QColor(255, 255, 255, 217));
    m_busyLabel->setAlignment(Qt::AlignHCenter);
    m_busyLabel->setWordWrap(true);
    layout->addWidget(m_busyLabel, 0, Qt::AlignHCenter);

    overlay->raise();
    return overlay;
}

QWidget *PlayerView::buildErrorOverlay()
{
    auto *overlay = new QWidget(m_frame);
    overlay->setAttribute(Qt::WA_StyledBackground, true);
    overlay->setStyleSheet(QStringLiteral("background: rgba(27, 30, 32, 235);"));

    auto *outer = new QVBoxLayout(overlay);
    outer->setContentsMargins(40, 20, 40, 20);
    outer->addStretch(1);

    auto *column = new QVBoxLayout;
    column->setSpacing(12);
    column->setAlignment(Qt::AlignHCenter);

    auto *iconBox = new QFrame;
    iconBox->setFixedSize(50, 50);
    iconBox->setStyleSheet(QStringLiteral(
        "background: rgba(61, 174, 233, 0.16); border-radius: 6px;"));
    auto *iconLayout = new QVBoxLayout(iconBox);
    iconLayout->setContentsMargins(0, 0, 0, 0);
    iconLayout->addWidget(new IconWidget(QStringLiteral("warning"), Theme::Accent, 26),
                          0, Qt::AlignCenter);
    column->addWidget(iconBox, 0, Qt::AlignHCenter);

    auto *title = overlayLabel(QStringLiteral("No se puede reproducir este canal"), 19,
                               Theme::Text, QFont::DemiBold);
    title->setAlignment(Qt::AlignHCenter);
    column->addWidget(title, 0, Qt::AlignHCenter);

    m_errorLabel = overlayLabel(QString(), 12, Theme::TextSecondary);
    m_errorLabel->setAlignment(Qt::AlignHCenter);
    m_errorLabel->setWordWrap(true);
    m_errorLabel->setMaximumWidth(520);
    column->addWidget(m_errorLabel, 0, Qt::AlignHCenter);

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(10);
    m_retryButton = new PillButton(QStringLiteral("Reintentar"), QStringLiteral("refresh"),
                                   PillButton::Style::Primary);
    connect(m_retryButton, &QAbstractButton::clicked, this, &PlayerView::retryRequested);
    m_websiteButton = new PillButton(QStringLiteral("Abrir web del canal"),
                                     QStringLiteral("external"));
    connect(m_websiteButton, &QAbstractButton::clicked, this,
            &PlayerView::openWebsiteRequested);
    buttons->addWidget(m_retryButton);
    buttons->addWidget(m_websiteButton);
    column->addLayout(buttons);

    outer->addLayout(column, 0);
    outer->addStretch(1);

    overlay->raise();
    return overlay;
}

QWidget *PlayerView::buildPipMessage()
{
    auto *panel = new QFrame(m_frame);
    panel->setStyleSheet(QStringLiteral(
        "QFrame { background: rgba(27, 30, 32, 214); border: 1px solid rgba(255, 255, 255, 41); "
        "border-radius: 6px; }"));
    auto *layout = new QHBoxLayout(panel);
    layout->setContentsMargins(18, 12, 18, 12);
    layout->setSpacing(10);
    layout->addWidget(new IconWidget(QStringLiteral("pip"), Theme::Accent, 20), 0,
                      Qt::AlignVCenter);
    layout->addWidget(overlayLabel(QStringLiteral("Reproduciendo en ventana PiP"), 12,
                                   Qt::white, QFont::Medium),
                      0, Qt::AlignVCenter);

    auto *back = new QPushButton(QStringLiteral("Volver aquí"));
    back->setCursor(Qt::PointingHandCursor);
    back->setFlat(true);
    back->setFont(Theme::font(12, QFont::Medium));
    back->setStyleSheet(QStringLiteral(
        "QPushButton { color: #3daee9; background: transparent; border: none; padding: 0; }"));
    connect(back, &QAbstractButton::clicked, this, &PlayerView::togglePip);
    layout->addWidget(back, 0, Qt::AlignVCenter);

    panel->raise();
    return panel;
}

QWidget *PlayerView::buildInfoCard()
{
    auto *card = new QFrame;
    card->setObjectName(QStringLiteral("infoCard"));
    card->setFixedHeight(156);
    card->setStyleSheet(QStringLiteral(
        "QFrame#infoCard { background: #232629; border: 1px solid #2c3033; border-radius: 6px; }"));

    auto *layout = new QHBoxLayout(card);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(14);

    m_infoBadge = new ChannelBadge(48);
    layout->addWidget(m_infoBadge, 0, Qt::AlignVCenter);

    auto *texts = new QVBoxLayout;
    texts->setSpacing(5);

    auto *nameRow = new QHBoxLayout;
    nameRow->setSpacing(8);
    m_infoName = new QLabel(QStringLiteral("Canal"));
    m_infoName->setFont(Theme::displayFont(18, QFont::DemiBold));
    m_infoName->setStyleSheet(QStringLiteral("color: #eff0f1; background: transparent;"));
    nameRow->addWidget(m_infoName, 0, Qt::AlignVCenter);
    auto *dot = new QLabel(QStringLiteral("●"));
    dot->setFont(Theme::font(7));
    dot->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
                           .arg(Theme::Green.name()));
    nameRow->addWidget(dot, 0, Qt::AlignVCenter);
    auto *live = new QLabel(QStringLiteral("EN DIRECTO"));
    live->setFont(Theme::font(9, QFont::DemiBold));
    live->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
                            .arg(Theme::Green.name()));
    nameRow->addWidget(live, 0, Qt::AlignVCenter);
    nameRow->addStretch(1);
    texts->addLayout(nameRow);

    m_infoProgram = new QLabel;
    m_infoProgram->setFont(Theme::font(11));
    m_infoProgram->setStyleSheet(QStringLiteral("color: #bdc3c7; background: transparent;"));
    texts->addWidget(m_infoProgram);

    m_infoDescription = new QLabel;
    m_infoDescription->setFont(Theme::font(10));
    m_infoDescription->setStyleSheet(QStringLiteral("color: #7f8c8d; background: transparent;"));
    m_infoDescription->setWordWrap(true);
    m_infoDescription->setMaximumHeight(34);
    texts->addWidget(m_infoDescription);
    texts->addStretch(1);

    layout->addLayout(texts, 1);

    auto *buttons = new QVBoxLayout;
    buttons->setSpacing(8);
    m_infoPip = new PillButton(QStringLiteral("Abrir PiP"), QStringLiteral("pip"));
    connect(m_infoPip, &QAbstractButton::clicked, this, &PlayerView::togglePip);
    buttons->addWidget(m_infoPip);
    auto *website = new PillButton(QStringLiteral("Web del canal"),
                                   QStringLiteral("external"));
    connect(website, &QAbstractButton::clicked, this, &PlayerView::openWebsiteRequested);
    buttons->addWidget(website);
    layout->addLayout(buttons);

    return card;
}

void PlayerView::setPlayer(QMediaPlayer *player)
{
    m_player = player;
    if (!m_player)
        return;

    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this] { refreshState(); });
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this] { refreshState(); });
    connect(m_player, &QMediaPlayer::hasVideoChanged, this, [this] { refreshState(); });
    connect(m_player, &QMediaPlayer::metaDataChanged, this, [this] { refreshState(); });
    connect(m_player, &QMediaPlayer::errorOccurred, this,
            [this](QMediaPlayer::Error error, const QString &) {
                if (error != QMediaPlayer::NoError)
                    refreshState();
            });

    refreshState();
}

void PlayerView::setAudioOutput(QAudioOutput *output)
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

void PlayerView::setChannel(const QVariantMap &channel)
{
    if (m_channel == channel)
        return;
    m_channel = channel;
    updateChannelLabels();
}

void PlayerView::setStream(const QVariantMap &stream)
{
    m_stream = stream;
    updateChannelLabels();
}

void PlayerView::setLoading(bool loading)
{
    if (m_loading == loading)
        return;
    m_loading = loading;
    refreshState();
}

void PlayerView::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    refreshState();
}

void PlayerView::setPipActive(bool active)
{
    if (m_pipActive == active)
        return;
    m_pipActive = active;
    refreshState();
}

void PlayerView::setImmersive(bool immersive)
{
    if (m_immersive == immersive)
        return;
    m_immersive = immersive;
    static_cast<VideoFrame *>(m_frame)->immersive = immersive;
    m_infoCard->setVisible(!immersive);
    m_rootLayout->setContentsMargins(0, 0, 0, immersive ? 0 : 18);
    m_controlsVisible = true;
    refreshState();
}

void PlayerView::updateChannelLabels()
{
    const QString name = m_channel.value(QStringLiteral("name")).toString();
    const QString plugin = m_channel.value(QStringLiteral("pluginName")).toString();
    const QString description = m_channel.value(QStringLiteral("description")).toString();

    QString program = m_stream.value(QStringLiteral("title")).toString();
    if (program.isEmpty() && m_player)
        program = m_player->metaData().value(QMediaMetaData::Title).toString();

    m_topName->setText(name.isEmpty() ? QStringLiteral("Canal") : name);
    m_topProgram->setText(program.isEmpty() ? QStringLiteral("Señal en directo")
                                            : QStringLiteral("Ahora: ") + program);
    m_pluginLabel->setText(plugin);

    m_infoName->setText(name.isEmpty() ? QStringLiteral("Canal") : name);
    m_infoProgram->setText(program.isEmpty() ? description
                                             : QStringLiteral("Ahora: ") + program);
    m_infoDescription->setText(description);

    m_topBadge->setChannel(m_channel);
    m_infoBadge->setChannel(m_channel);
}

void PlayerView::togglePlayback()
{
    if (!m_player)
        return;
    if (m_player->playbackState() == QMediaPlayer::PlayingState)
        m_player->pause();
    else
        m_player->play();
}

void PlayerView::refreshState()
{
    const QMediaPlayer::MediaStatus status = m_player ? m_player->mediaStatus()
                                                      : QMediaPlayer::NoMedia;
    m_busy = m_loading || status == QMediaPlayer::LoadingMedia
        || status == QMediaPlayer::BufferingMedia || status == QMediaPlayer::StalledMedia;
    m_playing = m_player && m_player->playbackState() == QMediaPlayer::PlayingState;

    QString playerError;
    if (m_player && m_player->error() != QMediaPlayer::NoError)
        playerError = m_player->errorString();
    const QString displayError = m_error.isEmpty() ? playerError : m_error;
    m_hasError = !displayError.isEmpty();

    m_topOverlay->setVisible(!m_immersive || m_controlsVisible);
    m_bottomOverlay->setVisible(!m_immersive || m_controlsVisible);

    m_busyOverlay->setVisible(m_busy && !m_hasError);
    m_busyLabel->setText(m_loading
                             ? QStringLiteral("Resolviendo la señal de %1…")
                                   .arg(m_channel.value(QStringLiteral("name")).toString()
                                            .isEmpty()
                                        ? QStringLiteral("el canal")
                                        : m_channel.value(QStringLiteral("name")).toString())
                             : QStringLiteral("Cargando vídeo…"));

    m_errorOverlay->setVisible(m_hasError);
    m_errorLabel->setText(displayError);

    m_pipMessage->setVisible(m_pipActive);

    m_playButton->setIconName(m_playing ? QStringLiteral("pause") : QStringLiteral("play"));
    m_playButton->setToolTip(m_playing ? QStringLiteral("Pausar (Espacio)")
                                       : QStringLiteral("Reproducir (Espacio)"));

    const bool muted = m_audio && m_audio->isMuted();
    m_muteButton->setIconName(muted ? QStringLiteral("volume-muted") : QStringLiteral("volume"));
    m_muteButton->setToolTip(muted ? QStringLiteral("Activar sonido (M)")
                                   : QStringLiteral("Silenciar (M)"));

    m_statusLabel->setText(
        QStringLiteral("<span style=\"color:%1;\">●</span> <span style=\"color:%2;\">%3</span>")
            .arg((m_busy ? Theme::Yellow : Theme::Green).name(),
                 (m_busy ? Theme::Yellow : Theme::Green).name(),
                 m_busy ? QStringLiteral("CARGANDO") : QStringLiteral("EN DIRECTO")));

    m_topPip->setActive(m_pipActive);
    m_bottomPip->setActive(m_pipActive);
    m_topFullscreen->setIconName(m_immersive ? QStringLiteral("fullscreen-exit")
                                             : QStringLiteral("fullscreen"));
    m_bottomFullscreen->setIconName(m_immersive ? QStringLiteral("fullscreen-exit")
                                                : QStringLiteral("fullscreen"));
    m_topFullscreen->setToolTip(m_immersive ? QStringLiteral("Salir de pantalla completa (F)")
                                            : QStringLiteral("Pantalla completa (F)"));
    m_bottomFullscreen->setToolTip(m_topFullscreen->toolTip());
    m_infoPip->setText(m_pipActive ? QStringLiteral("Cerrar PiP")
                                   : QStringLiteral("Abrir PiP"));

    layoutOverlays();
    updateChannelLabels();
}

void PlayerView::layoutOverlays()
{
    if (!m_frame)
        return;

    const int width = m_frame->width();
    const int height = m_frame->height();

    m_video->setGeometry(m_frame->rect());
    m_clickCatcher->setGeometry(m_frame->rect());

    m_topOverlay->setGeometry(0, 0, width, 64);
    m_bottomOverlay->setGeometry(0, height - 60, width, 60);

    const QSize busySize(320, 84);
    m_busyOverlay->setGeometry((width - busySize.width()) / 2,
                               (height - busySize.height()) / 2,
                               busySize.width(), busySize.height());

    m_errorOverlay->setGeometry(m_frame->rect());

    m_pipMessage->adjustSize();
    m_pipMessage->move((width - m_pipMessage->width()) / 2,
                       (height - m_pipMessage->height()) / 2);

    m_topOverlay->raise();
    m_busyOverlay->raise();
    m_pipMessage->raise();
    m_bottomOverlay->raise();
    m_errorOverlay->raise();
}

bool PlayerView::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_frame || watched == m_video || watched == m_clickCatcher) {
        switch (event->type()) {
        case QEvent::Enter:
        case QEvent::MouseMove:
        case QEvent::HoverMove:
            if (!m_controlsVisible) {
                m_controlsVisible = true;
                refreshState();
            }
            if (m_immersive)
                m_hideTimer->start();
            break;
        case QEvent::Leave:
            if (m_immersive)
                m_hideTimer->start();
            break;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void PlayerView::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    layoutOverlays();
}
