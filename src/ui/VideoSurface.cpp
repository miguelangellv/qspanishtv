#include "ui/VideoSurface.h"

#include <QGraphicsScene>
#include <QGraphicsVideoItem>
#include <QResizeEvent>
#include <QVideoSink>

VideoSurface::VideoSurface(QWidget *parent)
    : QGraphicsView(parent)
{
    setObjectName(QStringLiteral("videoSurface"));
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setAlignment(Qt::AlignCenter);
    setBackgroundBrush(Qt::black);
    setStyleSheet(QStringLiteral("QGraphicsView#videoSurface { background: black; border: none; }"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAttribute(Qt::WA_OpaquePaintEvent, true);

    m_scene = new QGraphicsScene(this);
    m_scene->setBackgroundBrush(Qt::black);
    setScene(m_scene);

    m_item = new QGraphicsVideoItem;
    m_item->setAspectRatioMode(Qt::KeepAspectRatio);
    m_scene->addItem(m_item);

    updateSceneGeometry();
}

QVideoSink *VideoSurface::videoSink() const
{
    return m_item->videoSink();
}

void VideoSurface::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    updateSceneGeometry();
}

void VideoSurface::updateSceneGeometry()
{
    if (!m_scene || !m_item)
        return;

    const QRect area = viewport()->rect();
    m_scene->setSceneRect(area);
    m_item->setPos(0, 0);
    m_item->setSize(area.size());
}
