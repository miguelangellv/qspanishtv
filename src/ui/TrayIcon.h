#pragma once

#include <QObject>
#include <QString>

class QAction;
class QMenu;
class QSystemTrayIcon;

/**
 * Icono de la bandeja del sistema.
 *
 * Permanece siempre visible. Un clic alterna entre la ventana normal y el PiP;
 * el menú contextual permite restaurar, cerrar el PiP o salir.
 */
class TrayIcon final : public QObject
{
    Q_OBJECT

public:
    explicit TrayIcon(QObject *parent = nullptr);
    ~TrayIcon() override;

    void show();
    void setPipActive(bool active);
    void setChannelName(const QString &name);

signals:
    void toggleRequested();
    void restoreRequested();
    void closePipRequested();
    void quitRequested();

private:
    void updateTooltip();

    QSystemTrayIcon *m_tray = nullptr;
    QMenu *m_menu = nullptr;
    QAction *m_closePip = nullptr;
    bool m_pipActive = false;
    QString m_channelName;
};
