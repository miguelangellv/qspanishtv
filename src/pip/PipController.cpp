#include "pip/PipController.h"

#ifdef QSPANISHTV_HAS_DBUS
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#endif
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QSaveFile>
#include <QStandardPaths>
#include <QWindow>

namespace {
constexpr auto kPipTitle = "Picture-in-Picture · QSpanishTV";
#ifdef QSPANISHTV_HAS_DBUS
constexpr auto kScriptName = "qspanishtv-pip";
#endif
} // namespace

PipController::PipController(QObject *parent)
    : QObject(parent)
{
    if (isKdeSession())
        m_backend = QStringLiteral("KWin");
}

bool PipController::isKdeSession() const
{
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP");
    const QString sessionDesktop = qEnvironmentVariable("XDG_SESSION_DESKTOP");
    const QString fullSession = qEnvironmentVariable("KDE_FULL_SESSION");
    return desktop.contains(QStringLiteral("KDE"), Qt::CaseInsensitive)
        || sessionDesktop.contains(QStringLiteral("KDE"), Qt::CaseInsensitive)
        || fullSession.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0;
}

void PipController::setWindow(QObject *windowObject)
{
    m_window = qobject_cast<QWindow *>(windowObject);
    if (!m_window) {
        qWarning() << "PipController: el objeto no es una QWindow";
        setStatus(QStringLiteral("No se pudo preparar la ventana PiP."));
        return;
    }

    configureWindow();
}

void PipController::configureWindow()
{
    if (!m_window)
        return;

    // Estos flags son el respaldo estándar. En KWin Wayland el script añade
    // "keep above" y evita que la ventana aparezca en la barra de tareas.
    m_window->setFlags(Qt::Tool
                       | Qt::FramelessWindowHint
                       | Qt::WindowStaysOnTopHint);
    m_window->setTitle(QString::fromUtf8(kPipTitle));

    // Qt 6.12 todavía no usa esta propiedad, pero es la etiqueta estándar de
    // Wayland (xdg-toplevel-tag-v1) y estará disponible en versiones futuras.
    m_window->setProperty("_q_wayland_toplevel_tag", QStringLiteral("pip"));
    m_window->setProperty("_q_wayland_toplevel_description",
                          QStringLiteral("Vídeo en ventana flotante"));
    m_window->setMinimumSize(QSize(240, 135));
}

void PipController::enter()
{
    if (m_active)
        return;
    if (!m_window) {
        setStatus(QStringLiteral("La ventana PiP aún no está disponible."));
        return;
    }

    configureWindow();

    // La regla se instala antes de mostrar la ventana: el script escucha
    // windowAdded y aplica los flags en cuanto KWin ve la superficie.
    if (isKdeSession()) {
        if (installKWinRule()) {
            setNative(true);
            setBackend(QStringLiteral("KWin"));
            setStatus(QStringLiteral("PiP nativo de KDE activo (siempre visible, sin marco)."));
        } else {
            setNative(false);
            setBackend(QStringLiteral("Ventana flotante"));
            setStatus(QStringLiteral("KWin no aceptó la regla; usando ventana siempre visible."));
        }
    } else {
        setNative(false);
        setBackend(QStringLiteral("Ventana flotante"));
        setStatus(QStringLiteral("Ventana flotante siempre visible."));
    }

    m_active = true;
    emit activeChanged();
}

void PipController::leave()
{
    if (!m_active)
        return;
    m_active = false;
    emit activeChanged();
    setStatus(QStringLiteral("PiP cerrado."));
}

void PipController::toggle()
{
    if (m_active)
        leave();
    else
        enter();
}

bool PipController::installKWinRule()
{
#ifdef QSPANISHTV_HAS_DBUS
    QFile resource(QStringLiteral(":/assets/kwin/qspanishtv-pip.js"));
    if (!resource.open(QIODevice::ReadOnly)) {
        qWarning() << "PipController: no se encontró el script de KWin en recursos";
        return false;
    }
    const QByteArray script = resource.readAll();

    const QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QDir().mkpath(tempDir);
    const QString scriptPath = tempDir + QStringLiteral("/qspanishtv-pip.js");

    QSaveFile file(scriptPath);
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "PipController: no se pudo escribir" << scriptPath;
        return false;
    }
    file.write(script);
    if (!file.commit()) {
        qWarning() << "PipController: no se pudo guardar" << scriptPath;
        return false;
    }

    QDBusInterface iface(QStringLiteral("org.kde.KWin"),
                         QStringLiteral("/Scripting"),
                         QStringLiteral("org.kde.kwin.Scripting"),
                         QDBusConnection::sessionBus());
    if (!iface.isValid()) {
        qWarning() << "PipController: interfaz de scripting de KWin no disponible:"
                   << iface.lastError().message();
        return false;
    }

    bool loaded = false;
    const QDBusReply<bool> loadedReply = iface.call(QStringLiteral("isScriptLoaded"),
                                                    QString::fromLatin1(kScriptName));
    if (loadedReply.isValid())
        loaded = loadedReply.value();

    // Si KWin ya tenía una versión anterior del script (por ejemplo, tras
    // actualizar la aplicación), se descarga para ejecutar siempre la actual.
    if (loaded) {
        const QDBusReply<bool> unloadReply = iface.call(QStringLiteral("unloadScript"),
                                                        QString::fromLatin1(kScriptName));
        if (!unloadReply.isValid())
            qWarning() << "PipController: KWin no descargó el script anterior:"
                       << unloadReply.error().message();
    }

    const QDBusReply<int> loadReply = iface.call(QStringLiteral("loadScript"),
                                                 scriptPath,
                                                 QString::fromLatin1(kScriptName));
    if (!loadReply.isValid() || loadReply.value() < 0) {
        qWarning() << "PipController: KWin no cargó el script:"
                   << (loadReply.isValid() ? QStringLiteral("id inválido")
                                           : loadReply.error().message());
        return false;
    }

    const QDBusReply<void> startReply = iface.call(QStringLiteral("start"));
    if (!startReply.isValid()) {
        qWarning() << "PipController: KWin no inició el script:"
                   << startReply.error().message();
        return false;
    }

    m_kwinRuleLoaded = true;
    return true;
#else
    // KWin solo existe en Linux; en el resto de plataformas se usa la ventana
    // flotante estándar de Qt.
    return false;
#endif
}

void PipController::setStatus(const QString &status)
{
    if (m_status == status)
        return;
    m_status = status;
    emit statusChanged();
}

void PipController::setNative(bool native)
{
    if (m_native == native)
        return;
    m_native = native;
    emit nativeChanged();
}

void PipController::setBackend(const QString &backend)
{
    if (m_backend == backend)
        return;
    m_backend = backend;
    emit backendChanged();
}
