#pragma once

#include <QAbstractButton>
#include <QColor>
#include <QString>

/** Botón cuadrado con un icono SVG, estado activo y efecto hover. */
class IconButton final : public QAbstractButton
{
    Q_OBJECT

public:
    explicit IconButton(const QString &iconName, const QString &tooltip = {},
                        bool compact = false, QWidget *parent = nullptr);

    void setIconName(const QString &name);
    void setIconColor(const QColor &color);
    void setActive(bool active);
    bool isActive() const { return m_active; }

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QString m_iconName;
    QColor m_iconColor;
    bool m_hasCustomColor = false;
    bool m_active = false;
    bool m_compact = false;
    bool m_hovered = false;
};
