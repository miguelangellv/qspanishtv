#pragma once

#include <QWidget>

class IconButton;
class QLabel;
class SearchField;

/** Barra superior con título, subtítulo, búsqueda y accesos rápidos. */
class TopBar final : public QWidget
{
    Q_OBJECT

public:
    explicit TopBar(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    void setSubtitle(const QString &subtitle);
    void setDiscoverMode(bool discover);
    bool searchHasFocus() const;
    QString searchText() const;

signals:
    void searchChanged(const QString &text);
    void reloadPlugins();
    void openSettings();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QLabel *m_title = nullptr;
    QLabel *m_subtitle = nullptr;
    SearchField *m_search = nullptr;
    IconButton *m_refresh = nullptr;
    IconButton *m_settings = nullptr;
};
