#include "ui/IconWidget.h"

#include "ui/Theme.h"

#include <QPainter>

IconWidget::IconWidget(const QString &name, const QColor &color, int size, QWidget *parent)
    : QWidget(parent)
    , m_name(name)
    , m_color(color)
    , m_size(size)
{
    setFixedSize(size, size);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void IconWidget::setIconName(const QString &name)
{
    if (m_name == name)
        return;
    m_name = name;
    update();
}

void IconWidget::setColor(const QColor &color)
{
    if (m_color == color)
        return;
    m_color = color;
    update();
}

void IconWidget::setIconSize(int size)
{
    if (m_size == size)
        return;
    m_size = size;
    setFixedSize(size, size);
    update();
}

QSize IconWidget::sizeHint() const
{
    return {m_size, m_size};
}

void IconWidget::paintEvent(QPaintEvent *)
{
    if (m_name.isEmpty())
        return;

    const QPixmap pixmap = Theme::iconPixmap(m_name, m_color, m_size,
                                             devicePixelRatioF());
    if (pixmap.isNull())
        return;

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawPixmap(rect(), pixmap);
}
