#pragma once

#include <QVariantMap>
#include <QWidget>

/** Tarjeta de canal de la vista Descubrir. */
class ChannelCard final : public QWidget
{
    Q_OBJECT

public:
    explicit ChannelCard(const QVariantMap &channel, QWidget *parent = nullptr);

    const QVariantMap &channel() const { return m_channel; }
    void setFeatured(bool featured);
    void setCardWidth(int width);

    QSize sizeHint() const override;

signals:
    void activated(const QVariantMap &channel);

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QVariantMap m_channel;
    bool m_featured = false;
    bool m_hovered = false;
};
