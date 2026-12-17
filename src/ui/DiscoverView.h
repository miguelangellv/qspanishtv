#pragma once

#include <QList>
#include <QVariantList>
#include <QVariantMap>
#include <QScrollArea>

class ChannelCard;
class FlowLayout;
class QLabel;
class QWidget;

/** Vista Descubrir: portada, buscador y cuadrícula de canales. */
class DiscoverView final : public QScrollArea
{
    Q_OBJECT

public:
    explicit DiscoverView(QWidget *parent = nullptr);

    void setChannels(const QVariantList &channels);
    void setSearchText(const QString &text);

signals:
    void channelActivated(const QVariantMap &channel);
    void openPlugins();

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    QVariantList visibleChannels() const;
    void rebuildGrid();
    void updateCardWidths();
    void updateHeader();

    QVariantList m_channels;
    QString m_searchText;
    QWidget *m_content = nullptr;
    QWidget *m_hero = nullptr;
    QLabel *m_sectionTitle = nullptr;
    QLabel *m_countLabel = nullptr;
    QWidget *m_gridHost = nullptr;
    FlowLayout *m_grid = nullptr;
    QList<ChannelCard *> m_cards;
    QWidget *m_emptyState = nullptr;
    QLabel *m_emptyLabel = nullptr;
};
