#pragma once

#include <QColor>
#include <QTimer>
#include <QWidget>

/** Indicador de carga giratorio. */
class Spinner final : public QWidget
{
    Q_OBJECT

public:
    explicit Spinner(int size = 34, QWidget *parent = nullptr);

    void setColor(const QColor &color);
    void setRunning(bool running);
    bool isRunning() const { return m_running; }

    QSize sizeHint() const override;

private:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

    QColor m_color;
    int m_size = 34;
    int m_angle = 0;
    bool m_running = true;
    QTimer m_timer;
};
