#pragma once

#include <QObject>
#include <QString>

class QWindow;

/**
 * Controla la ventana PiP.
 *
 * En KDE se integra con KWin mediante un pequeño script que marca la ventana
 * como "keep above", sin taskbar y en todos los escritorios. En otros
 * escritorios se usan los flags estándar de Qt (siempre visible y sin marco).
 *
 * Qt 6 todavía no expone xx-pip-v1, el protocolo nativo de PiP de KWin, así que
 * la integración con KWin se hace por su API de scripting, que no requiere
 * recompilar ni reiniciar la sesión.
 */
class PipController final : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool active READ isActive NOTIFY activeChanged)
    Q_PROPERTY(bool native READ isNative NOTIFY nativeChanged)
    Q_PROPERTY(QString backend READ backend NOTIFY backendChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)

public:
    explicit PipController(QObject *parent = nullptr);

    bool isActive() const { return m_active; }
    bool isNative() const { return m_native; }
    QString backend() const { return m_backend; }
    QString status() const { return m_status; }

    Q_INVOKABLE void setWindow(QObject *windowObject);
    Q_INVOKABLE void enter();
    Q_INVOKABLE void leave();
    Q_INVOKABLE void toggle();

signals:
    void activeChanged();
    void nativeChanged();
    void backendChanged();
    void statusChanged();

private:
    bool isKdeSession() const;
    bool installKWinRule();
    void setStatus(const QString &status);
    void setNative(bool native);
    void setBackend(const QString &backend);
    void configureWindow();

    QWindow *m_window = nullptr;
    bool m_active = false;
    bool m_native = false;
    bool m_kwinRuleLoaded = false;
    QString m_backend = QStringLiteral("Ventana flotante");
    QString m_status = QStringLiteral("Listo");
};
