#include "pip/PipController.h"
#include "plugins/PluginManager.h"
#include "settings/SettingsStore.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QApplication>
#include <QFileInfo>
#include <QIcon>
#include <QPalette>
#include <QStyle>
#include <QStyleFactory>

namespace {
// Qt 6.12 usa por defecto su backend nativo de PipeWire, pero el applet de
// volumen de Plasma (PulseAudioQt) solo puede mover las corrientes que ve por
// la API de PulseAudio. Para que el selector de salida de KDE funcione, se usa
// la interfaz de PulseAudio de PipeWire (pipewire-pulse), que sigue pasando
// por PipeWire. Si el usuario ya ha elegido un backend, se respeta.
void preferPipeWireCompatibleAudioBackend()
{
    if (!qEnvironmentVariableIsEmpty("QT_AUDIO_BACKEND"))
        return;

    const QString runtimeDir = qEnvironmentVariable("XDG_RUNTIME_DIR");
    const QString pulseServer = qEnvironmentVariable("PULSE_SERVER");
    const bool hasPulseSocket = !runtimeDir.isEmpty()
        && QFileInfo::exists(runtimeDir + QStringLiteral("/pulse/native"));

    if (hasPulseSocket || !pulseServer.isEmpty())
        qputenv("QT_AUDIO_BACKEND", QByteArrayLiteral("pulseaudio"));
}

// Los canales que separan audio y vídeo se reproducen con una lista HLS
// mínima guardada en un archivo temporal que apunta a segmentos remotos.
// FFmpeg solo permite abrir los protocolos de su lista blanca, así que se
// amplía para incluir tanto el archivo local como la red.
void allowLocalAndNetworkProtocols()
{
    if (!qEnvironmentVariableIsEmpty("QT_FFMPEG_PROTOCOL_WHITELIST"))
        return;

    qputenv("QT_FFMPEG_PROTOCOL_WHITELIST",
            QByteArrayLiteral("file,crypto,data,http,https,tcp,tls"));
}

void applyBreezePalette()
{
    // Se usa el estilo Breeze de Plasma cuando está disponible para que menús,
    // tooltips, diálogos y controles nativos tengan el mismo dibujo que el
    // resto del escritorio. Fusion queda como respaldo fuera de KDE.
    const QStringList styles = QStyleFactory::keys();
    bool breezeApplied = false;
    for (const QString &candidate : styles) {
        if (candidate.compare(QStringLiteral("breeze"), Qt::CaseInsensitive) == 0) {
            QApplication::setStyle(candidate);
            breezeApplied = true;
            break;
        }
    }
    if (!breezeApplied)
        QApplication::setStyle(QStringLiteral("Fusion"));

    QPalette palette;
    palette.setColor(QPalette::Window, Theme::Bg);
    palette.setColor(QPalette::WindowText, Theme::Text);
    palette.setColor(QPalette::Base, Theme::Surface);
    palette.setColor(QPalette::AlternateBase, Theme::BgSoft);
    palette.setColor(QPalette::Text, Theme::Text);
    palette.setColor(QPalette::Button, Theme::SurfaceRaised);
    palette.setColor(QPalette::ButtonText, Theme::Text);
    palette.setColor(QPalette::BrightText, Qt::white);
    palette.setColor(QPalette::Highlight, Theme::Accent);
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::ToolTipBase, Theme::SurfaceRaised);
    palette.setColor(QPalette::ToolTipText, Theme::Text);
    palette.setColor(QPalette::PlaceholderText, Theme::Muted);
    palette.setColor(QPalette::Link, Theme::Accent);
    palette.setColor(QPalette::LinkVisited, QColor(QStringLiteral("#9b59b6")));
    palette.setColor(QPalette::Disabled, QPalette::Text, Theme::Faint);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, Theme::Faint);
    palette.setColor(QPalette::Disabled, QPalette::WindowText, Theme::Faint);
    qApp->setPalette(palette);

    qApp->setFont(Theme::font(13));
    qApp->setStyleSheet(QStringLiteral(
        "QToolTip { color: #eff0f1; background: #2f3437; border: 1px solid #3b4045; "
        "border-radius: 4px; padding: 4px 8px; }"
        "QMenu { background: #232629; color: #eff0f1; border: 1px solid #3b4045; "
        "padding: 4px; }"
        "QMenu::item { padding: 6px 18px; border-radius: 3px; }"
        "QMenu::item:selected { background: #3daee9; color: #ffffff; }"
        "QMenu::separator { height: 1px; background: #3b4045; margin: 4px 8px; }"
        "QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }"
        "QScrollBar::handle:vertical { background: #4a4f52; border-radius: 4px; "
        "min-height: 24px; }"
        "QScrollBar::handle:vertical:hover { background: #5a6064; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }"));
}
} // namespace

int main(int argc, char *argv[])
{
    preferPipeWireCompatibleAudioBackend();
    allowLocalAndNetworkProtocols();

    // QApplication (y no QGuiApplication) porque toda la interfaz usa Qt Widgets.
    QApplication app(argc, argv);
    // La ventana principal se oculta al activar el PiP: la aplicación debe
    // seguir viva aunque no quede ninguna ventana visible (el icono de la
    // bandeja permite recuperarla).
    app.setQuitOnLastWindowClosed(false);

    QCoreApplication::setOrganizationName(QStringLiteral("QSpanishTV"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("qspanishtv.local"));
    QCoreApplication::setApplicationName(QStringLiteral("QSpanishTV"));
    QCoreApplication::setApplicationVersion(QStringLiteral(QSPANISHTV_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("qspanishtv"));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/assets/icons/app.svg")));

    applyBreezePalette();

    PluginManager pluginManager;
    PipController pipController;
    SettingsStore settingsStore;

    QObject::connect(&app, &QGuiApplication::aboutToQuit, &pluginManager, &PluginManager::stop);

    MainWindow window(&pluginManager, &pipController, &settingsStore);
    window.show();

    return app.exec();
}
