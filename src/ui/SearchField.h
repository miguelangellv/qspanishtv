#pragma once

#include <QLineEdit>

class QAction;

/** Campo de búsqueda con icono y botón de limpiar. */
class SearchField final : public QLineEdit
{
    Q_OBJECT

public:
    explicit SearchField(QWidget *parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;

private:
    void updateIcons(bool focused);
    void updateClearAction();

    QAction *m_searchAction = nullptr;
    QAction *m_clearAction = nullptr;
};
