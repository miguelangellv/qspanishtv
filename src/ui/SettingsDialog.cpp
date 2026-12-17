#include "ui/SettingsDialog.h"

#include "pip/PipController.h"
#include "plugins/PluginManager.h"
#include "settings/SettingsStore.h"
#include "ui/IconButton.h"
#include "ui/PillButton.h"
#include "ui/Theme.h"
#include "ui/ToggleSwitch.h"
#include "ui/VolumeSlider.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace {
QLabel *settingsLabel(const QString &text, int pixelSize, const QColor &color,
                      int weight = QFont::Normal)
{
    auto *label = new QLabel(text);
    label->setFont(Theme::font(pixelSize, weight));
    label->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
                             .arg(color.name(QColor::HexArgb)));
    return label;
}

QLabel *sectionTitle(const QString &text)
{
    return settingsLabel(text, 12, Theme::Text, QFont::DemiBold);
}

QFrame *card()
{
    auto *frame = new QFrame;
    frame->setObjectName(QStringLiteral("settingsCard"));
    frame->setStyleSheet(QStringLiteral(
        "QFrame#settingsCard { background: #232629; border: 1px solid #2c3033; "
        "border-radius: 6px; }"));
    return frame;
}

QFrame *separator()
{
    auto *line = new QFrame;
    line->setFixedHeight(1);
    line->setStyleSheet(QStringLiteral("background: #2c3033; border: none;"));
    return line;
}

QWidget *switchRow(const QString &title, const QString &subtitle, ToggleSwitch *toggle)
{
    auto *row = new QWidget;
    row->setFixedHeight(54);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);

    auto *texts = new QVBoxLayout;
    texts->setSpacing(3);
    texts->addWidget(settingsLabel(title, 12, Theme::Text, QFont::Medium));
    auto *subtitleLabel = settingsLabel(subtitle, 10, Theme::Muted);
    subtitleLabel->setWordWrap(true);
    subtitleLabel->setMaximumHeight(30);
    texts->addWidget(subtitleLabel);
    layout->addLayout(texts, 1);
    layout->addWidget(toggle, 0, Qt::AlignVCenter);
    return row;
}

QWidget *infoRow(const QString &label, QLabel *value, bool monospace = false)
{
    auto *row = new QWidget;
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);
    layout->addWidget(settingsLabel(label, 11, Theme::Muted), 0, Qt::AlignTop);
    layout->addStretch(1);
    if (monospace) {
        QFont font = Theme::font(10);
        font.setFamilies({QStringLiteral("monospace")});
        value->setFont(font);
    }
    layout->addWidget(value, 0, Qt::AlignTop);
    return row;
}
} // namespace

SettingsDialog::SettingsDialog(PluginManager *plugins, PipController *pip,
                               SettingsStore *settings, QWidget *parent)
    : QDialog(parent)
    , m_plugins(plugins)
    , m_pip(pip)
    , m_settings(settings)
{
    setWindowTitle(QStringLiteral("Ajustes · QSpanishTV"));
    setModal(true);
    setWindowModality(Qt::WindowModal);
    setMinimumSize(444, 640);
    setStyleSheet(QStringLiteral("QDialog { background: #1b1e20; }"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto *scroll = new QScrollArea;
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: #1b1e20; border: none; }"));

    auto *content = new QWidget;
    content->setAutoFillBackground(false);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(12);

    auto *header = new QHBoxLayout;
    header->setSpacing(12);
    auto *titles = new QVBoxLayout;
    titles->setSpacing(3);
    titles->addWidget(settingsLabel(QStringLiteral("Ajustes"), 20, Theme::Text, QFont::DemiBold));
    titles->addWidget(settingsLabel(QStringLiteral("Reproducción, plugins y ventana PiP"), 11,
                                    Theme::Muted));
    header->addLayout(titles, 1);
    auto *close = new IconButton(QStringLiteral("close"), QStringLiteral("Cerrar ajustes"));
    connect(close, &QAbstractButton::clicked, this, &QDialog::reject);
    header->addWidget(close, 0, Qt::AlignVCenter);
    layout->addLayout(header);
    layout->addSpacing(4);

    layout->addWidget(sectionTitle(QStringLiteral("Reproducción")));
    layout->addWidget(buildPlaybackCard());

    layout->addWidget(sectionTitle(QStringLiteral("Plugins de canales")));
    layout->addWidget(buildPluginsCard());

    layout->addWidget(sectionTitle(QStringLiteral("Ventana PiP")));
    layout->addWidget(buildPipCard());

    layout->addWidget(sectionTitle(QStringLiteral("Acerca de")));
    layout->addWidget(buildAboutCard());

    auto *footer = settingsLabel(
        QStringLiteral("Televisión española en directo desde sus emisiones web. "
                       "Los canales pertenecen a sus respectivos titulares."),
        9, Theme::Faint);
    footer->setWordWrap(true);
    layout->addWidget(footer);
    layout->addStretch(1);

    scroll->setWidget(content);
    outer->addWidget(scroll);

    connect(m_settings, &SettingsStore::volumeChanged, this, [this] {
        if (!m_volume)
            return;
        m_volume->setVolume(m_settings->volume());
        m_volumeValue->setText(
            QString::number(qRound(m_settings->volume() * 100)) + QStringLiteral(" %"));
    });
    connect(m_settings, &SettingsStore::startWithLastChannelChanged, this, [this] {
        QSignalBlocker blocker(m_lastChannel);
        m_lastChannel->setChecked(m_settings->startWithLastChannel());
    });
    connect(m_settings, &SettingsStore::autoPipChanged, this, [this] {
        QSignalBlocker blocker(m_autoPip);
        m_autoPip->setChecked(m_settings->autoPip());
    });
    connect(m_plugins, &PluginManager::pluginsChanged, this, &SettingsDialog::refreshPlugins);
    connect(m_plugins, &PluginManager::channelsChanged, this, &SettingsDialog::refreshPlugins);
    connect(m_pip, &PipController::activeChanged, this, &SettingsDialog::refreshPip);
    connect(m_pip, &PipController::nativeChanged, this, &SettingsDialog::refreshPip);
    connect(m_pip, &PipController::backendChanged, this, &SettingsDialog::refreshPip);
    connect(m_pip, &PipController::statusChanged, this, &SettingsDialog::refreshPip);

    refresh();
}

QWidget *SettingsDialog::buildPlaybackCard()
{
    auto *frame = card();
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(16);

    auto *volumeLayout = new QVBoxLayout;
    volumeLayout->setSpacing(6);
    auto *volumeHeader = new QHBoxLayout;
    volumeHeader->addWidget(settingsLabel(QStringLiteral("Volumen"), 12, Theme::Text,
                                          QFont::Medium), 1);
    m_volumeValue = settingsLabel(QString(), 11, Theme::Muted);
    volumeHeader->addWidget(m_volumeValue, 0, Qt::AlignVCenter);
    volumeLayout->addLayout(volumeHeader);

    m_volume = new VolumeSlider;
    connect(m_volume, &VolumeSlider::volumeChanged, this, [this](qreal value) {
        m_settings->setVolume(value);
        if (value > 0)
            m_settings->setMuted(false);
        m_volumeValue->setText(QString::number(qRound(value * 100)) + QStringLiteral(" %"));
    });
    volumeLayout->addWidget(m_volume);
    layout->addLayout(volumeLayout);

    layout->addWidget(separator());

    m_lastChannel = new ToggleSwitch;
    connect(m_lastChannel, &QAbstractButton::toggled, this, [this](bool checked) {
        m_settings->setStartWithLastChannel(checked);
    });
    layout->addWidget(switchRow(QStringLiteral("Continuar con el último canal"),
                                QStringLiteral("Al abrir la aplicación, reproduce el canal que "
                                               "estabas viendo."),
                                m_lastChannel));

    layout->addWidget(separator());

    m_autoPip = new ToggleSwitch;
    connect(m_autoPip, &QAbstractButton::toggled, this, [this](bool checked) {
        m_settings->setAutoPip(checked);
    });
    layout->addWidget(switchRow(QStringLiteral("Abrir PiP al empezar"),
                                QStringLiteral("Muestra el vídeo en una ventana flotante en "
                                               "cuanto haya señal."),
                                m_autoPip));

    return frame;
}

QWidget *SettingsDialog::buildPluginsCard()
{
    auto *frame = card();
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(12);

    m_pluginSummary = settingsLabel(QString(), 12, Theme::Text, QFont::Medium);
    m_pluginSummary->setWordWrap(true);
    layout->addWidget(m_pluginSummary);

    m_pluginList = new QWidget;
    m_pluginList->setAutoFillBackground(false);
    m_pluginLayout = new QVBoxLayout(m_pluginList);
    m_pluginLayout->setContentsMargins(0, 0, 0, 0);
    m_pluginLayout->setSpacing(8);
    layout->addWidget(m_pluginList);

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    auto *reload = new PillButton(QStringLiteral("Recargar"), QStringLiteral("refresh"));
    reload->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(reload, &QAbstractButton::clicked, this, [this] { m_plugins->reloadPlugins(); });
    buttons->addWidget(reload, 1);
    auto *open = new PillButton(QStringLiteral("Abrir carpeta"), QStringLiteral("external"));
    open->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(open, &QAbstractButton::clicked, this, [this] { m_plugins->openPluginFolder(); });
    buttons->addWidget(open, 1);
    layout->addLayout(buttons);

    layout->addWidget(settingsLabel(QStringLiteral("Carpeta de usuario"), 9, Theme::Muted,
                                    QFont::Bold));
    m_userDirectory = settingsLabel(QString(), 10, Theme::TextSecondary);
    QFont mono = Theme::font(10);
    mono.setFamilies({QStringLiteral("monospace")});
    m_userDirectory->setFont(mono);
    m_userDirectory->setWordWrap(true);
    layout->addWidget(m_userDirectory);

    auto *hint = settingsLabel(
        QStringLiteral("Copia un archivo .so en esa carpeta y la aplicación lo cargará "
                       "automáticamente, sin recompilar ni reiniciar."),
        10, Theme::Muted);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    return frame;
}

QWidget *SettingsDialog::buildPipCard()
{
    auto *frame = card();
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(12);

    auto *top = new QHBoxLayout;
    top->setSpacing(8);
    m_pipDot = settingsLabel(QStringLiteral("●"), 10, Theme::Faint);
    top->addWidget(m_pipDot, 0, Qt::AlignVCenter);
    m_pipActive = settingsLabel(QStringLiteral("Inactiva"), 12, Theme::TextSecondary,
                                QFont::DemiBold);
    top->addWidget(m_pipActive, 0, Qt::AlignVCenter);
    m_pipBackend = new QLabel;
    m_pipBackend->setAlignment(Qt::AlignCenter);
    m_pipBackend->setFixedHeight(20);
    m_pipBackend->setFont(Theme::font(9, QFont::DemiBold));
    top->addWidget(m_pipBackend, 0, Qt::AlignVCenter);
    top->addStretch(1);
    layout->addLayout(top);

    m_pipStatus = settingsLabel(QString(), 11, Theme::TextSecondary);
    m_pipStatus->setWordWrap(true);
    layout->addWidget(m_pipStatus);

    m_pipToggle = new PillButton(QStringLiteral("Abrir ventana PiP"), QStringLiteral("pip"));
    m_pipToggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(m_pipToggle, &QAbstractButton::clicked, this, [this] { m_pip->toggle(); });
    layout->addWidget(m_pipToggle);

    auto *hint = settingsLabel(
        QStringLiteral("En KDE, la ventana se mantiene siempre visible, sin marco, en todos "
                       "los escritorios y fuera de la barra de tareas."),
        10, Theme::Muted);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    return frame;
}

QWidget *SettingsDialog::buildAboutCard()
{
    auto *frame = card();
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(10);

    layout->addWidget(infoRow(QStringLiteral("Aplicación"),
                              settingsLabel(QStringLiteral("QSpanishTV ") + QCoreApplication::applicationVersion(),
                                            11, Theme::TextSecondary, QFont::Medium)));
    layout->addWidget(infoRow(QStringLiteral("Qt"),
                              settingsLabel(QString::fromLatin1(qVersion()), 11,
                                            Theme::TextSecondary, QFont::Medium)));
    layout->addWidget(infoRow(QStringLiteral("Plataforma"),
                              settingsLabel(QStringLiteral("Linux · Qt Widgets"), 11,
                                            Theme::TextSecondary, QFont::Medium)));

    m_channelCount = settingsLabel(QString(), 11, Theme::TextSecondary, QFont::Medium);
    layout->addWidget(infoRow(QStringLiteral("Canales"), m_channelCount));

    layout->addWidget(separator());

    m_configPath = settingsLabel(QString(), 11, Theme::Faint);
    m_configPath->setWordWrap(true);
    layout->addWidget(infoRow(QStringLiteral("Configuración"), m_configPath, true));

    return frame;
}

void SettingsDialog::refresh()
{
    m_volume->setVolume(m_settings->volume());
    m_volumeValue->setText(QString::number(qRound(m_settings->volume() * 100))
                           + QStringLiteral(" %"));

    {
        QSignalBlocker blocker(m_lastChannel);
        m_lastChannel->setChecked(m_settings->startWithLastChannel());
    }
    {
        QSignalBlocker blocker(m_autoPip);
        m_autoPip->setChecked(m_settings->autoPip());
    }

    m_configPath->setText(m_settings->configPath());
    m_userDirectory->setText(m_plugins->userPluginDirectory());

    refreshPlugins();
    refreshPip();
}

void SettingsDialog::refreshPlugins()
{
    const QVariantList plugins = m_plugins->plugins();
    const int channels = m_plugins->channelCount();

    m_pluginSummary->setText(
        m_plugins->hasPlugins()
            ? Theme::formatCount(plugins.size(), QStringLiteral("plugin cargado"),
                                 QStringLiteral("plugins cargados"))
                  + QStringLiteral(" · ")
                  + Theme::formatCount(channels, QStringLiteral("canal"),
                                       QStringLiteral("canales"))
            : QStringLiteral("No hay plugins cargados"));

    while (QLayoutItem *item = m_pluginLayout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }

    for (const QVariant &entry : plugins) {
        const QVariantMap plugin = entry.toMap();
        const bool error = plugin.value(QStringLiteral("status")).toString()
            == QStringLiteral("error");

        auto *row = new QFrame;
        row->setObjectName(QStringLiteral("pluginRow"));
        row->setStyleSheet(QStringLiteral(
            "QFrame#pluginRow { background: #202427; border: 1px solid #2c3033; "
            "border-radius: 4px; }"));
        auto *rowLayout = new QVBoxLayout(row);
        rowLayout->setContentsMargins(12, 11, 12, 11);
        rowLayout->setSpacing(3);

        auto *head = new QHBoxLayout;
        head->setSpacing(8);
        auto *dot = settingsLabel(QStringLiteral("●"), 10,
                                  error ? Theme::Red : Theme::Green);
        head->addWidget(dot, 0, Qt::AlignVCenter);
        head->addWidget(settingsLabel(plugin.value(QStringLiteral("name")).toString(), 12,
                                      Theme::Text, QFont::DemiBold),
                        0, Qt::AlignVCenter);
        head->addWidget(settingsLabel(QStringLiteral("v")
                                          + plugin.value(QStringLiteral("version")).toString(),
                                      10, Theme::Muted),
                        0, Qt::AlignVCenter);
        head->addStretch(1);
        const int pluginChannels = plugin.value(QStringLiteral("channelCount")).toInt();
        head->addWidget(settingsLabel(
                            error ? QStringLiteral("ERROR")
                                  : Theme::formatCount(pluginChannels, QStringLiteral("CANAL"),
                                                       QStringLiteral("CANALES"))
                                        .toUpper(),
                            9, error ? Theme::Red : Theme::Muted, QFont::Bold),
                        0, Qt::AlignVCenter);
        rowLayout->addLayout(head);

        const QString description = error
            ? plugin.value(QStringLiteral("error")).toString()
            : plugin.value(QStringLiteral("description")).toString();
        auto *descriptionLabel = settingsLabel(description.isEmpty()
                                                   ? QStringLiteral("No se pudo cargar el plugin.")
                                                   : description,
                                               10, error ? Theme::Red : Theme::Muted);
        descriptionLabel->setWordWrap(true);
        rowLayout->addWidget(descriptionLabel);

        auto *path = settingsLabel(plugin.value(QStringLiteral("path")).toString(), 9,
                                   Theme::Faint);
        QFont mono = Theme::font(9);
        mono.setFamilies({QStringLiteral("monospace")});
        path->setFont(mono);
        path->setWordWrap(true);
        rowLayout->addWidget(path);

        m_pluginLayout->addWidget(row);
    }

    if (m_channelCount)
        m_channelCount->setText(Theme::formatCount(channels, QStringLiteral("canal"),
                                                   QStringLiteral("canales")));
    if (m_userDirectory)
        m_userDirectory->setText(m_plugins->userPluginDirectory());
}

void SettingsDialog::refreshPip()
{
    if (!m_pip)
        return;

    const bool active = m_pip->isActive();
    m_pipDot->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
                                .arg((active ? Theme::Green : Theme::Faint).name()));
    m_pipActive->setText(active ? QStringLiteral("Activa") : QStringLiteral("Inactiva"));
    m_pipActive->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
                                   .arg((active ? Theme::Green : Theme::TextSecondary).name()));

    m_pipBackend->setText(m_pip->backend());
    m_pipBackend->setStyleSheet(
        QStringLiteral("color: %1; background: %2; border-radius: 4px; padding: 0 8px;")
            .arg((m_pip->isNative() ? Theme::Green : Theme::TextSecondary).name(),
                 (m_pip->isNative() ? Theme::alpha(Theme::Green, 0.18).name(QColor::HexArgb)
                                    : Theme::SurfaceRaised.name())));

    m_pipStatus->setText(m_pip->status());
    m_pipToggle->setText(active ? QStringLiteral("Cerrar ventana PiP")
                                : QStringLiteral("Abrir ventana PiP"));
    m_pipToggle->setStyle(active ? PillButton::Style::Raised : PillButton::Style::Primary);
}

void SettingsDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    refresh();

    const int height = parentWidget() ? qMin(parentWidget()->height(), 900) : 800;
    resize(444, qMax(640, height));

    if (parentWidget()) {
        const QPoint topRight = parentWidget()->mapToGlobal(
            QPoint(parentWidget()->width(), 0));
        move(topRight.x() - width(), topRight.y());
    }
}
