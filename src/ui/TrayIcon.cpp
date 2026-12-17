#include "ui/TrayIcon.h"

#include <QAction>
#include <QIcon>
#include <QMenu>
#include <QSystemTrayIcon>

TrayIcon::TrayIcon(QObject *parent)
    : QObject(parent)
    , m_tray(new QSystemTrayIcon(this))
{
    m_tray->setIcon(QIcon(QStringLiteral(":/assets/icons/tray.svg")));
    m_tray->setToolTip(QStringLiteral("QSpanishTV"));

    m_menu = new QMenu;

    auto *restore = m_menu->addAction(QStringLiteral("Mostrar QSpanishTV"));
    connect(restore, &QAction::triggered, this, &TrayIcon::restoreRequested);

    m_closePip = m_menu->addAction(QStringLiteral("Cerrar ventana PiP"));
    m_closePip->setEnabled(false);
    connect(m_closePip, &QAction::triggered, this, &TrayIcon::closePipRequested);

    m_menu->addSeparator();

    auto *quit = m_menu->addAction(QStringLiteral("Salir"));
    connect(quit, &QAction::triggered, this, &TrayIcon::quitRequested);

    m_tray->setContextMenu(m_menu);

    connect(m_tray, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                switch (reason) {
                case QSystemTrayIcon::Trigger:
                case QSystemTrayIcon::DoubleClick:
                    emit toggleRequested();
                    break;
                case QSystemTrayIcon::MiddleClick:
                    emit restoreRequested();
                    break;
                default:
                    break;
                }
            });

    updateTooltip();
}

TrayIcon::~TrayIcon()
{
    m_tray->hide();
    delete m_menu;
}

void TrayIcon::show()
{
    m_tray->show();
}

void TrayIcon::setPipActive(bool active)
{
    m_pipActive = active;
    m_closePip->setEnabled(active);
    updateTooltip();
}

void TrayIcon::setChannelName(const QString &name)
{
    m_channelName = name;
    updateTooltip();
}

void TrayIcon::updateTooltip()
{
    QString tooltip = m_channelName.isEmpty() ? QStringLiteral("QSpanishTV") : m_channelName;
    if (m_pipActive)
        tooltip += QStringLiteral(" · PiP");
    m_tray->setToolTip(tooltip);
}
