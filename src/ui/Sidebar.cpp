#include "ui/Sidebar.h"

#include "plugins/PluginManager.h"
#include "ui/IconButton.h"
#include "ui/IconWidget.h"
#include "ui/SidebarChannelItem.h"
#include "ui/Theme.h"

#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QVBoxLayout>

#include <functional>

/** Botón de navegación con icono y texto. */
class NavButton final : public QAbstractButton
{
public:
    NavButton(const QString &iconName, const QString &text, QWidget *parent = nullptr)
        : QAbstractButton(parent)
        , m_iconName(iconName)
    {
        setText(text);
        setCursor(Qt::PointingHandCursor);
        setFixedHeight(36);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    void setActive(bool active)
    {
        if (m_active == active)
            return;
        m_active = active;
        update();
    }

    QSize sizeHint() const override { return {200, 36}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QRectF area = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        if (m_active || m_hovered) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(m_active ? Theme::Accent : Theme::SurfaceHover);
            painter.drawRoundedRect(area, Theme::RadiusSmall, Theme::RadiusSmall);
        }

        const QColor iconColor = m_active ? Qt::white : Theme::TextSecondary;
        const QPixmap icon = Theme::iconPixmap(m_iconName, iconColor, 16, devicePixelRatioF());
        if (!icon.isNull())
            painter.drawPixmap(QRectF(10, (height() - 16) / 2.0, 16, 16), icon,
                               QRectF(icon.rect()));

        painter.setFont(Theme::font(12, QFont::Medium));
        painter.setPen(m_active ? QColor(Qt::white) : Theme::TextSecondary);
        painter.drawText(QRect(34, 0, width() - 38, height()),
                         Qt::AlignLeft | Qt::AlignVCenter, text());
    }

    void enterEvent(QEnterEvent *event) override
    {
        m_hovered = true;
        update();
        QAbstractButton::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        m_hovered = false;
        update();
        QAbstractButton::leaveEvent(event);
    }

private:
    QString m_iconName;
    bool m_active = false;
    bool m_hovered = false;
};

/** Marco que reacciona a un clic en toda su superficie. */
class ClickableFrame final : public QFrame
{
public:
    explicit ClickableFrame(QWidget *parent = nullptr)
        : QFrame(parent)
    {
        setCursor(Qt::PointingHandCursor);
    }

    std::function<void()> onClick;

protected:
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())
            && onClick) {
            onClick();
        }
        QFrame::mouseReleaseEvent(event);
    }
};

namespace {
QLabel *makeLabel(const QString &text, int pixelSize, const QColor &color,
                  int weight = QFont::Normal)
{
    auto *label = new QLabel(text);
    label->setFont(Theme::font(pixelSize, weight));
    label->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
                             .arg(color.name()));
    return label;
}
} // namespace

Sidebar::Sidebar(PluginManager *plugins, QWidget *parent)
    : QWidget(parent)
    , m_plugins(plugins)
{
    setFixedWidth(Theme::SidebarWidth);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 20, 14, 14);
    layout->setSpacing(0);

    auto *header = new QHBoxLayout;
    header->setSpacing(10);

    auto *logo = new QFrame;
    logo->setFixedSize(38, 38);
    logo->setStyleSheet(QStringLiteral("background: %1; border-radius: 6px;")
                            .arg(Theme::Accent.name()));
    auto *logoLayout = new QVBoxLayout(logo);
    logoLayout->setContentsMargins(0, 0, 0, 0);
    auto *logoIcon = new IconWidget(QStringLiteral("play"), Qt::white, 19);
    logoLayout->addWidget(logoIcon, 0, Qt::AlignCenter);
    header->addWidget(logo, 0, Qt::AlignVCenter);

    auto *brand = new QVBoxLayout;
    brand->setSpacing(1);
    brand->addWidget(makeLabel(QStringLiteral("QSpanishTV"), 16, Theme::Text, QFont::Bold));
    brand->addWidget(makeLabel(QStringLiteral("Televisión en directo"), 9, Theme::Muted,
                               QFont::Medium));
    header->addLayout(brand, 1);

    layout->addLayout(header);
    layout->addSpacing(16);

    m_discoverButton = new NavButton(QStringLiteral("tv"), QStringLiteral("Descubrir"));
    connect(m_discoverButton, &QAbstractButton::clicked, this, &Sidebar::openDiscover);
    layout->addWidget(m_discoverButton);

    layout->addSpacing(14);

    auto *channelHeader = new QHBoxLayout;
    channelHeader->setSpacing(8);
    channelHeader->addWidget(makeLabel(QStringLiteral("Canales"), 11, Theme::TextSecondary,
                                       QFont::Medium));

    m_channelCount = makeLabel(QStringLiteral("0"), 9, Theme::TextSecondary, QFont::DemiBold);
    m_channelCount->setAlignment(Qt::AlignCenter);
    m_channelCount->setFixedHeight(18);
    m_channelCount->setMinimumWidth(24);
    m_channelCount->setStyleSheet(QStringLiteral(
        "color: #bdc3c7; background: #2f3437; border-radius: 4px; padding: 0 6px;"));
    channelHeader->addWidget(m_channelCount);
    channelHeader->addStretch(1);
    layout->addLayout(channelHeader);

    layout->addSpacing(8);

    m_scroll = new QScrollArea;
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    m_scroll->viewport()->setAutoFillBackground(false);

    m_channelContainer = new QWidget;
    m_channelContainer->setAutoFillBackground(false);
    m_channelLayout = new QVBoxLayout(m_channelContainer);
    m_channelLayout->setContentsMargins(0, 0, 0, 0);
    m_channelLayout->setSpacing(2);
    m_channelLayout->addStretch(1);
    m_scroll->setWidget(m_channelContainer);
    layout->addWidget(m_scroll, 1);

    layout->addSpacing(12);

    auto *pluginCard = new ClickableFrame;
    pluginCard->setFixedHeight(72);
    pluginCard->setStyleSheet(QStringLiteral(
        "QFrame { background: #232629; border: 1px solid #2c3033; border-radius: 6px; }"));
    pluginCard->onClick = [this] { emit openPlugins(); };

    auto *pluginLayout = new QHBoxLayout(pluginCard);
    pluginLayout->setContentsMargins(10, 10, 10, 10);
    pluginLayout->setSpacing(9);

    auto *pluginBadge = new QFrame;
    pluginBadge->setFixedSize(32, 32);
    pluginBadge->setStyleSheet(QStringLiteral(
        "background: #2f3437; border: none; border-radius: 4px;"));
    auto *pluginBadgeLayout = new QVBoxLayout(pluginBadge);
    pluginBadgeLayout->setContentsMargins(0, 0, 0, 0);
    pluginBadgeLayout->addWidget(new IconWidget(QStringLiteral("plugins"), Theme::Accent, 16),
                                 0, Qt::AlignCenter);
    pluginLayout->addWidget(pluginBadge, 0, Qt::AlignVCenter);

    auto *pluginTexts = new QVBoxLayout;
    pluginTexts->setSpacing(2);
    m_pluginSummary = makeLabel(QStringLiteral("Sin plugins"), 11, Theme::Text, QFont::DemiBold);
    m_channelSummary = makeLabel(QStringLiteral("Copia un plugin en la carpeta"), 9, Theme::Muted);
    pluginTexts->addWidget(m_pluginSummary);
    pluginTexts->addWidget(m_channelSummary);
    pluginLayout->addLayout(pluginTexts, 1);

    auto *reload = new IconButton(QStringLiteral("refresh"),
                                  QStringLiteral("Recargar plugins"), true);
    reload->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    connect(reload, &QAbstractButton::clicked, this, &Sidebar::reloadPlugins);
    pluginLayout->addWidget(reload, 0, Qt::AlignVCenter);

    layout->addWidget(pluginCard);
    layout->addSpacing(8);

    auto *settings = new NavButton(QStringLiteral("settings"), QStringLiteral("Ajustes"));
    connect(settings, &QAbstractButton::clicked, this, &Sidebar::openSettings);
    layout->addWidget(settings);

    refreshPluginSummary();
}

void Sidebar::setChannels(const QVariantList &channels)
{
    if (m_channels == channels)
        return;
    m_channels = channels;
    m_channelCount->setText(QString::number(channels.size()));
    rebuildChannels();
}

void Sidebar::setCurrentKey(const QString &key)
{
    if (m_currentKey == key)
        return;
    m_currentKey = key;
    for (SidebarChannelItem *item : m_items)
        item->setCurrent(item->channel().value(QStringLiteral("key")).toString() == key);
}

void Sidebar::setDiscoverActive(bool active)
{
    static_cast<NavButton *>(m_discoverButton)->setActive(active);
}

void Sidebar::refreshPluginSummary()
{
    const int pluginCount = m_plugins ? m_plugins->plugins().size() : 0;
    const int channelCount = m_plugins ? m_plugins->channelCount() : 0;

    m_pluginSummary->setText(pluginCount > 0
                                 ? Theme::formatCount(pluginCount, QStringLiteral("plugin"),
                                                      QStringLiteral("plugins"))
                                 : QStringLiteral("Sin plugins"));
    m_channelSummary->setText(channelCount > 0
                                  ? Theme::formatCount(channelCount,
                                                       QStringLiteral("canal disponible"),
                                                       QStringLiteral("canales disponibles"))
                                  : QStringLiteral("Copia un plugin en la carpeta"));
}

void Sidebar::rebuildChannels()
{
    for (SidebarChannelItem *item : m_items) {
        m_channelLayout->removeWidget(item);
        item->deleteLater();
    }
    m_items.clear();

    for (int i = 0; i < m_channels.size(); ++i) {
        const QVariantMap channel = m_channels.at(i).toMap();
        auto *item = new SidebarChannelItem(channel, m_channelContainer);
        item->setCurrent(channel.value(QStringLiteral("key")).toString() == m_currentKey);
        connect(item, &SidebarChannelItem::activated, this, &Sidebar::channelActivated);
        m_channelLayout->insertWidget(m_channelLayout->count() - 1, item);
        m_items.append(item);
    }
}

void Sidebar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), Theme::BgSoft);

    painter.setPen(QPen(Theme::BorderSoft, 1.0));
    painter.drawLine(QPointF(width() - 0.5, 0), QPointF(width() - 0.5, height()));
}
