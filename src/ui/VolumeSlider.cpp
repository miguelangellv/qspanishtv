#include "ui/VolumeSlider.h"

VolumeSlider::VolumeSlider(QWidget *parent)
    : QSlider(Qt::Horizontal, parent)
{
    setRange(0, 1000);
    setFixedHeight(26);
    setCursor(Qt::PointingHandCursor);
    setStyleSheet(QStringLiteral(
        "QSlider { background: transparent; }"
        "QSlider::groove:horizontal { height: 4px; background: #3b4045; border-radius: 2px; }"
        "QSlider::sub-page:horizontal { background: #3daee9; border-radius: 2px; }"
        "QSlider::add-page:horizontal { background: #3b4045; border-radius: 2px; }"
        "QSlider::handle:horizontal { width: 12px; height: 12px; margin: -4px 0; "
        "border-radius: 6px; background: #eff0f1; }"
        "QSlider::handle:horizontal:hover { background: #ffffff; }"));

    connect(this, &QSlider::valueChanged, this, [this](int value) {
        if (!m_updating)
            emit volumeChanged(value / 1000.0);
    });
}

qreal VolumeSlider::volume() const
{
    return value() / 1000.0;
}

void VolumeSlider::setVolume(qreal volume)
{
    const int target = qRound(qBound<qreal>(0.0, volume, 1.0) * 1000.0);
    if (target == value())
        return;
    m_updating = true;
    setValue(target);
    m_updating = false;
}
