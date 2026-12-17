#pragma once

#include <QVariantMap>
#include <QWidget>

/** Fila de un canal en la barra lateral. */
class SidebarChannelItem final : public QWidget
{
    Q_OBJECT

public:
    explicit SidebarChannelItem(const QVariantMap &channel, QWidget *parent = nullptr);

    const QVariantMap &channel() const { return m_channel; }
    void setCurrent(bool current);
    bool isCurrent() const { return m_current; }

signals:
    void activated(const QVariantMap &channel);

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QVariantMap m_channel;
    bool m_current = false;
    bool m_hovered = false;
};
