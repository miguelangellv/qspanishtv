#pragma once

#include <QAbstractButton>
#include <QPropertyAnimation>

/** Interruptor tipo móvil, animado. */
class ToggleSwitch final : public QAbstractButton
{
    Q_OBJECT
    Q_PROPERTY(qreal position READ position WRITE setPosition)

public:
    explicit ToggleSwitch(QWidget *parent = nullptr);

    qreal position() const { return m_position; }
    void setPosition(qreal position);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void checkStateSet() override;
    void nextCheckState() override;

private:
    qreal m_position = 0.0;
    QPropertyAnimation m_animation;
};
