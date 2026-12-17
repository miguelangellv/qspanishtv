#pragma once

#include <QColor>
#include <QWidget>

/** Icono SVG tintado, sin estado ni interacción. */
class IconWidget final : public QWidget
{
    Q_OBJECT

public:
    explicit IconWidget(const QString &name, const QColor &color, int size,
                        QWidget *parent = nullptr);

    void setIconName(const QString &name);
    void setColor(const QColor &color);
    void setIconSize(int size);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString m_name;
    QColor m_color;
    int m_size = 20;
};
