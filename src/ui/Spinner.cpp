#include "ui/Spinner.h"

#include "ui/Theme.h"

#include <QPainter>

Spinner::Spinner(int size, QWidget *parent)
    : QWidget(parent)
    , m_color(Theme::Accent)
    , m_size(size)
{
    setFixedSize(size, size);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);

    m_timer.setInterval(16);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        m_angle = (m_angle + 8) % 360;
        update();
    });
    m_timer.start();
}

void Spinner::setColor(const QColor &color)
{
    if (m_color == color)
        return;
    m_color = color;
    update();
}

void Spinner::setRunning(bool running)
{
    if (m_running == running)
        return;
    m_running = running;
    if (m_running && isVisible())
        m_timer.start();
    else
        m_timer.stop();
    update();
}

QSize Spinner::sizeHint() const
{
    return {m_size, m_size};
}

void Spinner::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal lineWidth = qMax<qreal>(2.0, m_size * 0.09);
    const QRectF arcRect(lineWidth / 2.0 + 1.0, lineWidth / 2.0 + 1.0,
                         m_size - lineWidth - 2.0, m_size - lineWidth - 2.0);

    QPen pen(m_color, lineWidth);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    // El arco ocupa 234 grados y gira. Qt usa dieciseisavos de grado.
    painter.drawArc(arcRect, -m_angle * 16, 234 * 16);
}

void Spinner::showEvent(QShowEvent *event)
{
    if (m_running)
        m_timer.start();
    QWidget::showEvent(event);
}

void Spinner::hideEvent(QHideEvent *event)
{
    m_timer.stop();
    QWidget::hideEvent(event);
}
