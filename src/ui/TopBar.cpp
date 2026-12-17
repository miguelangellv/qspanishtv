#include "ui/TopBar.h"

#include "ui/IconButton.h"
#include "ui/SearchField.h"
#include "ui/Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>

TopBar::TopBar(QWidget *parent)
    : QWidget(parent)
{
    setFixedHeight(Theme::TopbarHeight);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(20, 0, 16, 0);
    layout->setSpacing(8);

    auto *titles = new QVBoxLayout;
    titles->setSpacing(2);
    m_title = new QLabel(QStringLiteral("Descubrir"));
    m_title->setFont(Theme::displayFont(18, QFont::DemiBold));
    m_title->setStyleSheet(QStringLiteral("color: #eff0f1; background: transparent;"));
    m_subtitle = new QLabel(QStringLiteral("Televisión española en directo"));
    m_subtitle->setFont(Theme::font(11));
    m_subtitle->setStyleSheet(QStringLiteral("color: #7f8c8d; background: transparent;"));
    titles->addWidget(m_title);
    titles->addWidget(m_subtitle);

    layout->addLayout(titles);
    layout->addStretch(1);

    m_search = new SearchField;
    m_search->setFixedWidth(260);
    connect(m_search, &QLineEdit::textChanged, this, &TopBar::searchChanged);
    layout->addWidget(m_search, 0, Qt::AlignVCenter);

    m_refresh = new IconButton(QStringLiteral("refresh"),
                               QStringLiteral("Recargar plugins (Ctrl+R)"));
    connect(m_refresh, &QAbstractButton::clicked, this, &TopBar::reloadPlugins);
    layout->addWidget(m_refresh, 0, Qt::AlignVCenter);

    m_settings = new IconButton(QStringLiteral("settings"), QStringLiteral("Ajustes"));
    connect(m_settings, &QAbstractButton::clicked, this, &TopBar::openSettings);
    layout->addWidget(m_settings, 0, Qt::AlignVCenter);
}

void TopBar::setTitle(const QString &title)
{
    m_title->setText(title);
}

void TopBar::setSubtitle(const QString &subtitle)
{
    m_subtitle->setText(subtitle);
}

void TopBar::setDiscoverMode(bool discover)
{
    m_search->setVisible(discover);
}

bool TopBar::searchHasFocus() const
{
    return m_search->hasFocus();
}

QString TopBar::searchText() const
{
    return m_search->text();
}

void TopBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), Theme::Bg);
    painter.setPen(QPen(Theme::BorderSoft, 1.0));
    painter.drawLine(QPointF(0, height() - 0.5), QPointF(width(), height() - 0.5));
}
