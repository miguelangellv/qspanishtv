#pragma once

#include <QAbstractButton>
#include <QString>

/** Botón redondeado con icono opcional y dos estilos: normal y primario. */
class PillButton final : public QAbstractButton
{
    Q_OBJECT

public:
    enum class Style { Raised, Primary };

    explicit PillButton(const QString &text, const QString &iconName = {},
                        Style style = Style::Raised, QWidget *parent = nullptr);

    void setIconName(const QString &name);
    void setStyle(Style style);
    Style style() const { return m_style; }

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QString m_iconName;
    Style m_style = Style::Raised;
    bool m_hovered = false;
};
