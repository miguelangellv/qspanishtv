#pragma once

#include <QSlider>

/** Deslizador de volumen con el aspecto del reproductor. */
class VolumeSlider final : public QSlider
{
    Q_OBJECT

public:
    explicit VolumeSlider(QWidget *parent = nullptr);

    qreal volume() const;
    void setVolume(qreal volume);

signals:
    void volumeChanged(qreal volume);

private:
    bool m_updating = false;
};
