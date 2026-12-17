#pragma once

#include <QVariantMap>
#include <QWidget>

/** Insignia redondeada de un canal: color, logo remoto o nombre corto. */
class ChannelBadge final : public QWidget
{
    Q_OBJECT

public:
    explicit ChannelBadge(int size, QWidget *parent = nullptr);

    void setChannel(const QVariantMap &channel);
    const QVariantMap &channel() const { return m_channel; }
    void setShowImage(bool showImage);
    void setBadgeSize(int size);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVariantMap m_channel;
    int m_size = 44;
    bool m_showImage = true;
};
