#include "ui/ToggleSwitch.h"

#include "ui/Theme.h"

#include <QPainter>

ToggleSwitch::ToggleSwitch(QWidget *parent)
    : QAbstractButton(parent)
{
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFixedSize(sizeHint());

    m_animation.setTargetObject(this);
    m_animation.setPropertyName("position");
    m_animation.setDuration(150);
    m_animation.setEasingCurve(QEasingCurve::OutCubic);
}

void ToggleSwitch::setPosition(qreal position)
{
    if (qFuzzyCompare(m_position, position))
        return;
    m_position = position;
    update();
}

QSize ToggleSwitch::sizeHint() const
{
    return {40, 22};
}

void ToggleSwitch::checkStateSet()
{
    m_animation.stop();
    m_animation.setStartValue(m_position);
    m_animation.setEndValue(isChecked() ? 1.0 : 0.0);
    m_animation.start();
    QAbstractButton::checkStateSet();
}

void ToggleSwitch::nextCheckState()
{
    setChecked(!isChecked());
}

void ToggleSwitch::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF track = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    painter.setPen(isChecked() ? Qt::NoPen : QPen(Theme::Border, 1.0));
    painter.setBrush(isChecked() ? Theme::Accent : Theme::SurfaceActive);
    painter.drawRoundedRect(track, track.height() / 2.0, track.height() / 2.0);

    const qreal handleSize = 16.0;
    const qreal travel = width() - handleSize - 4.0;
    const qreal x = 2.0 + travel * qBound<qreal>(0.0, m_position, 1.0);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::white);
    painter.drawEllipse(QRectF(x, 3.0, handleSize, handleSize));
}
