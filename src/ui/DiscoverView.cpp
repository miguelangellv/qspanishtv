#include "ui/DiscoverView.h"

#include "ui/ChannelBadge.h"
#include "ui/ChannelCard.h"
#include "ui/FlowLayout.h"
#include "ui/IconWidget.h"
#include "ui/PillButton.h"
#include "ui/Theme.h"

#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QVBoxLayout>

#include <functional>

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

/** Punto de color. */
class Dot final : public QWidget
{
public:
    explicit Dot(const QColor &color, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_color(color)
    {
        setFixedSize(7, 7);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_color);
        painter.drawEllipse(rect());
    }

private:
    QColor m_color;
};

/** Etiqueta compacta con borde redondeado. */
class Chip final : public QWidget
{
public:
    explicit Chip(const QString &text, QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setText(text);
    }

    void setText(const QString &text)
    {
        m_text = text;
        const QFontMetrics metrics(Theme::font(9, QFont::Medium));
        setFixedSize(metrics.horizontalAdvance(text) + 16, 22);
        update();
    }

    QString text() const { return m_text; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QRectF area = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        painter.setPen(QPen(Theme::BorderSoft, 1.0));
        painter.setBrush(Theme::SurfaceRaised);
        painter.drawRoundedRect(area, Theme::RadiusSmall, Theme::RadiusSmall);
        painter.setFont(Theme::font(9, QFont::Medium));
        painter.setPen(Theme::Muted);
        painter.drawText(rect(), Qt::AlignCenter, m_text);
    }

private:
    QString m_text;
};

/** Portada de la vista Descubrir. */
class HeroPanel final : public QWidget
{
public:
    explicit HeroPanel(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setMinimumHeight(272);

        auto *root = new QHBoxLayout(this);
        root->setContentsMargins(28, 26, 28, 24);
        root->setSpacing(28);

        auto *left = new QVBoxLayout;
        left->setSpacing(12);

        auto *liveRow = new QHBoxLayout;
        liveRow->setSpacing(7);
        liveRow->addWidget(new Dot(Theme::Green), 0, Qt::AlignVCenter);
        m_live = makeLabel(QString(), 10, Theme::Muted, QFont::Medium);
        liveRow->addWidget(m_live, 0, Qt::AlignVCenter);
        liveRow->addStretch(1);
        left->addLayout(liveRow);

        m_title = makeLabel(QString(), 30, Theme::Text, QFont::Bold);
        m_title->setWordWrap(true);
        m_title->setStyleSheet(QStringLiteral("color: #eff0f1; background: transparent;"));
        left->addWidget(m_title);

        m_description = makeLabel(QString(), 13, Theme::TextSecondary);
        m_description->setWordWrap(true);
        m_description->setMaximumWidth(520);
        left->addWidget(m_description);

        auto *buttons = new QHBoxLayout;
        buttons->setSpacing(10);
        m_primary = new PillButton(QString(), QStringLiteral("play"), PillButton::Style::Primary);
        m_secondary = new PillButton(QStringLiteral("Gestionar plugins"),
                                     QStringLiteral("plugins"));
        connect(m_primary, &QAbstractButton::clicked, this, [this] {
            if (!m_channel.isEmpty() && onActivate)
                onActivate(m_channel);
            else if (onOpenPlugins)
                onOpenPlugins();
        });
        connect(m_secondary, &QAbstractButton::clicked, this, [this] {
            if (onOpenPlugins)
                onOpenPlugins();
        });
        buttons->addWidget(m_primary);
        buttons->addWidget(m_secondary);
        buttons->addStretch(1);
        left->addLayout(buttons);

        auto *chips = new QHBoxLayout;
        chips->setSpacing(8);
        m_chipCount = new Chip(QStringLiteral("0 canales"));
        chips->addWidget(m_chipCount);
        chips->addWidget(new Chip(QStringLiteral("Plugins .so")));
        chips->addWidget(new Chip(QStringLiteral("PiP KDE")));
        chips->addStretch(1);
        left->addLayout(chips);

        root->addLayout(left, 1);

        auto *right = new QVBoxLayout;
        right->setSpacing(8);
        right->addStretch(1);
        m_badge = new ChannelBadge(84);
        right->addWidget(m_badge, 0, Qt::AlignHCenter);
        m_category = makeLabel(QStringLiteral("Sin canales"), 11, Theme::TextSecondary,
                               QFont::Medium);
        m_category->setAlignment(Qt::AlignHCenter);
        right->addWidget(m_category, 0, Qt::AlignHCenter);
        right->addStretch(1);
        root->addLayout(right, 0);
    }

    std::function<void(const QVariantMap &)> onActivate;
    std::function<void()> onOpenPlugins;

    void setChannel(const QVariantMap &channel)
    {
        m_channel = channel;
        m_badge->setChannel(channel);

        if (!channel.isEmpty()) {
            const QString name = channel.value(QStringLiteral("name")).toString();
            m_live->setText(name.toUpper() + QStringLiteral("  ·  EN DIRECTO"));
            m_title->setText(QStringLiteral("Televisión española\nen directo."));
            m_description->setText(QStringLiteral(
                "Antena 3 y los canales de Atresmedia, sin abrir el navegador. "
                "Plugins independientes y ventana PiP nativa en KDE."));
            m_primary->setText(QStringLiteral("Ver ") + name);
            m_primary->setIconName(QStringLiteral("play"));
            m_category->setText(channel.value(QStringLiteral("category")).toString());
        } else {
            m_live->setText(QStringLiteral("QSPANISHTV"));
            m_title->setText(QStringLiteral("Añade tu primer canal."));
            m_description->setText(QStringLiteral(
                "Copia un plugin de canal en la carpeta de plugins y recarga. "
                "La aplicación no necesita recompilarse."));
            m_primary->setText(QStringLiteral("Abrir carpeta de plugins"));
            m_primary->setIconName(QStringLiteral("external"));
            m_category->setText(QStringLiteral("Sin canales"));
        }

        update();
    }

    void setChannelCount(int count)
    {
        const QString text = Theme::formatCount(count, QStringLiteral("canal"),
                                                QStringLiteral("canales"));
        m_chipCount->setText(text);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QRectF area = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

        QPainterPath path;
        path.addRoundedRect(area, Theme::Radius, Theme::Radius);
        painter.fillPath(path, Theme::Surface);

        const QColor accent = m_channel.isEmpty() ? Theme::Accent
                                                  : Theme::channelColor(m_channel);

        // Tinte muy suave del color del canal: Breeze mantiene las tarjetas
        // planas, sin halos ni degradados llamativos.
        painter.save();
        painter.setClipPath(path);
        QLinearGradient gradient(0, 0, width(), height());
        gradient.setColorAt(0.0, Theme::alpha(accent, 0.16));
        gradient.setColorAt(0.55, Theme::alpha(accent, 0.03));
        gradient.setColorAt(1.0, Theme::alpha(accent, 0.0));
        painter.fillRect(rect(), gradient);
        painter.restore();

        painter.setPen(QPen(Theme::BorderSoft, 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(path);
    }

private:
    QVariantMap m_channel;
    QLabel *m_live = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_description = nullptr;
    PillButton *m_primary = nullptr;
    PillButton *m_secondary = nullptr;
    ChannelBadge *m_badge = nullptr;
    QLabel *m_category = nullptr;
    Chip *m_chipCount = nullptr;
};
} // namespace

DiscoverView::DiscoverView(QWidget *parent)
    : QScrollArea(parent)
{
    setFrameShape(QFrame::NoFrame);
    setWidgetResizable(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setStyleSheet(QStringLiteral("QScrollArea { background: #1b1e20; border: none; }"));
    viewport()->setAutoFillBackground(false);

    m_content = new QWidget;
    m_content->setAutoFillBackground(false);
    auto *layout = new QVBoxLayout(m_content);
    layout->setContentsMargins(20, 8, 20, 40);
    layout->setSpacing(20);

    auto *hero = new HeroPanel;
    hero->onActivate = [this](const QVariantMap &channel) { emit channelActivated(channel); };
    hero->onOpenPlugins = [this] { emit openPlugins(); };
    m_hero = hero;
    layout->addWidget(m_hero);

    auto *section = new QHBoxLayout;
    section->setSpacing(8);
    m_sectionTitle = makeLabel(QStringLiteral("Todos los canales"), 13, Theme::Text,
                               QFont::DemiBold);
    section->addWidget(m_sectionTitle, 0, Qt::AlignVCenter);

    m_countLabel = new QLabel(QStringLiteral("0"));
    m_countLabel->setAlignment(Qt::AlignCenter);
    m_countLabel->setFixedHeight(20);
    m_countLabel->setMinimumWidth(28);
    m_countLabel->setFont(Theme::font(9, QFont::Medium));
    m_countLabel->setStyleSheet(QStringLiteral(
        "color: #bdc3c7; background: #2f3437; border-radius: 4px; padding: 0 7px;"));
    section->addWidget(m_countLabel, 0, Qt::AlignVCenter);
    section->addStretch(1);
    layout->addLayout(section);

    m_gridHost = new QWidget;
    m_gridHost->setAutoFillBackground(false);
    m_grid = new FlowLayout(m_gridHost, 0, 16, 16);
    layout->addWidget(m_gridHost);

    auto *empty = new QFrame;
    empty->setFixedHeight(140);
    empty->setStyleSheet(QStringLiteral(
        "QFrame { background: #232629; border: 1px solid #2c3033; border-radius: 6px; }"));
    auto *emptyLayout = new QVBoxLayout(empty);
    emptyLayout->setContentsMargins(20, 20, 20, 20);
    emptyLayout->setSpacing(8);
    auto *emptyIcon = new IconWidget(QStringLiteral("search"), Theme::Muted, 26);
    emptyLayout->addWidget(emptyIcon, 0, Qt::AlignHCenter);
    m_emptyLabel = makeLabel(QString(), 13, Theme::TextSecondary);
    m_emptyLabel->setAlignment(Qt::AlignHCenter);
    emptyLayout->addWidget(m_emptyLabel, 0, Qt::AlignHCenter);
    m_emptyState = empty;
    layout->addWidget(m_emptyState);

    auto *footer = new QFrame;
    footer->setFixedHeight(64);
    footer->setStyleSheet(QStringLiteral(
        "QFrame { background: transparent; border: 1px solid #2c3033; border-radius: 6px; }"));
    auto *footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(20, 0, 16, 0);
    footerLayout->setSpacing(12);
    footerLayout->addWidget(new IconWidget(QStringLiteral("info"), Theme::Muted, 18), 0,
                            Qt::AlignVCenter);
    auto *footerTexts = new QVBoxLayout;
    footerTexts->setSpacing(2);
    footerTexts->addWidget(makeLabel(QStringLiteral("Plugins sin recompilar"), 11,
                                     Theme::TextSecondary, QFont::DemiBold));
    footerTexts->addWidget(makeLabel(QStringLiteral(
                                        "Cada canal vive en su propia biblioteca .so. Copia una "
                                        "nueva en la carpeta de plugins y aparecerá aquí."),
                                    9, Theme::Muted));
    footerLayout->addLayout(footerTexts, 1);
    auto *openFolder = new PillButton(QStringLiteral("Abrir carpeta"),
                                      QStringLiteral("external"));
    connect(openFolder, &QAbstractButton::clicked, this, &DiscoverView::openPlugins);
    footerLayout->addWidget(openFolder, 0, Qt::AlignVCenter);
    layout->addWidget(footer);

    layout->addStretch(1);
    setWidget(m_content);

    rebuildGrid();
    updateHeader();
}

void DiscoverView::setChannels(const QVariantList &channels)
{
    if (m_channels == channels)
        return;
    m_channels = channels;
    const QVariantMap hero = channels.isEmpty() ? QVariantMap() : channels.first().toMap();
    auto *heroPanel = static_cast<HeroPanel *>(m_hero);
    heroPanel->setChannel(hero);
    heroPanel->setChannelCount(channels.size());
    rebuildGrid();
    updateHeader();
}

void DiscoverView::setSearchText(const QString &text)
{
    if (m_searchText == text)
        return;
    m_searchText = text;
    rebuildGrid();
    updateHeader();
}

QVariantList DiscoverView::visibleChannels() const
{
    const QString query = m_searchText.trimmed();
    if (query.isEmpty())
        return m_channels;

    QVariantList result;
    for (const QVariant &entry : m_channels) {
        const QVariantMap channel = entry.toMap();
        const QString haystack = (channel.value(QStringLiteral("name")).toString()
                                  + QLatin1Char(' ')
                                  + channel.value(QStringLiteral("category")).toString()
                                  + QLatin1Char(' ')
                                  + channel.value(QStringLiteral("pluginName")).toString())
                                     .toLower();
        if (haystack.contains(query.toLower()))
            result.append(channel);
    }
    return result;
}

void DiscoverView::rebuildGrid()
{
    for (ChannelCard *card : m_cards) {
        m_grid->removeWidget(card);
        card->deleteLater();
    }
    m_cards.clear();

    const QVariantList channels = visibleChannels();
    for (const QVariant &entry : channels) {
        auto *card = new ChannelCard(entry.toMap(), m_gridHost);
        connect(card, &ChannelCard::activated, this, &DiscoverView::channelActivated);
        m_grid->addWidget(card);
        m_cards.append(card);
    }

    m_emptyState->setVisible(channels.isEmpty());
    m_emptyLabel->setText(QStringLiteral("No hay canales que coincidan con «%1».")
                              .arg(m_searchText));

    updateCardWidths();
    m_gridHost->updateGeometry();
}

void DiscoverView::updateCardWidths()
{
    const int available = qMax(230, viewport()->width() - 40);
    const int columns = qBound(1, available / 280, 4);
    const int cardWidth = qMax(230, (available - 16 * (columns - 1)) / columns);
    for (ChannelCard *card : m_cards)
        card->setCardWidth(cardWidth);
    m_grid->invalidate();
}

void DiscoverView::updateHeader()
{
    const int count = visibleChannels().size();
    m_countLabel->setText(QString::number(count));
    m_sectionTitle->setText(m_searchText.trimmed().isEmpty()
                                ? QStringLiteral("Todos los canales")
                                : QStringLiteral("Resultados"));
}

void DiscoverView::resizeEvent(QResizeEvent *event)
{
    QScrollArea::resizeEvent(event);
    updateCardWidths();
}
