#pragma once

#include <QTimer>
#include <QWidget>

class QGraphicsOpacityEffect;
class QPropertyAnimation;

/** Aviso flotante temporal en la parte inferior de la ventana. */
class Toast final : public QWidget
{
    Q_OBJECT

public:
    enum class Tone { Info, Success, Error };

    explicit Toast(QWidget *parent = nullptr);

    void showMessage(const QString &message, Tone tone = Tone::Info);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QColor toneColor() const;
    QString toneIcon() const;
    void fadeTo(qreal opacity, bool hideAfter);

    QString m_message;
    Tone m_tone = Tone::Info;
    QGraphicsOpacityEffect *m_effect = nullptr;
    QPropertyAnimation *m_animation = nullptr;
    QTimer m_timer;
};
