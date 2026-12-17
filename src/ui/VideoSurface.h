#pragma once

#include <QGraphicsView>

class QGraphicsScene;
class QGraphicsVideoItem;
class QVideoSink;
class QResizeEvent;

/**
 * Superficie de vídeo basada en QGraphicsVideoItem.
 *
 * QVideoWidget se dibuja en una superficie nativa propia que, especialmente en
 * Wayland, queda por encima de cualquier widget hermano: los controles
 * superpuestos desaparecían detrás del vídeo. Un QGraphicsView normal permite
 * apilar widgets de interfaz encima del vídeo sin ventanas adicionales.
 */
class VideoSurface final : public QGraphicsView
{
    Q_OBJECT

public:
    explicit VideoSurface(QWidget *parent = nullptr);

    QVideoSink *videoSink() const;

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void updateSceneGeometry();

    QGraphicsScene *m_scene = nullptr;
    QGraphicsVideoItem *m_item = nullptr;
};
