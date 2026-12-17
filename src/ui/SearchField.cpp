#include "ui/SearchField.h"

#include "ui/Theme.h"

#include <QAction>
#include <QKeyEvent>
#include <QPainter>
#include <QPixmap>

SearchField::SearchField(QWidget *parent)
    : QLineEdit(parent)
{
    setPlaceholderText(QStringLiteral("Buscar canal..."));
    setClearButtonEnabled(false);
    setFixedHeight(34);
    setMinimumWidth(180);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    QPalette pal = palette();
    pal.setColor(QPalette::Base, Theme::Surface);
    pal.setColor(QPalette::Text, Theme::Text);
    pal.setColor(QPalette::PlaceholderText, Theme::Muted);
    pal.setColor(QPalette::Highlight, Theme::Accent);
    pal.setColor(QPalette::HighlightedText, Qt::white);
    setPalette(pal);

    setStyleSheet(QStringLiteral(
        "QLineEdit { background: #232629; color: #eff0f1; border: 1px solid #2c3033; "
        "border-radius: 4px; padding-left: 2px; padding-right: 2px; }"
        "QLineEdit:focus { background: #232629; border: 1px solid #3daee9; }"));

    m_searchAction = addAction(QIcon(), QLineEdit::LeadingPosition);
    m_searchAction->setEnabled(false);

    m_clearAction = addAction(QIcon(), QLineEdit::TrailingPosition);
    connect(m_clearAction, &QAction::triggered, this, [this] {
        clear();
        setFocus(Qt::OtherFocusReason);
    });

    updateIcons(false);
    updateClearAction();

    connect(this, &QLineEdit::textChanged, this, [this] { updateClearAction(); });
}

void SearchField::updateIcons(bool focused)
{
    const QColor searchColor = focused ? Theme::TextSecondary : Theme::Muted;
    const QPixmap search = Theme::iconPixmap(QStringLiteral("search"), searchColor, 15,
                                             devicePixelRatioF());
    m_searchAction->setIcon(QIcon(search));

    const QPixmap clear = Theme::iconPixmap(QStringLiteral("close"), Theme::Muted, 13,
                                            devicePixelRatioF());
    m_clearAction->setIcon(QIcon(clear));
}

void SearchField::updateClearAction()
{
    if (m_clearAction)
        m_clearAction->setVisible(!text().isEmpty());
}

void SearchField::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        if (!text().isEmpty())
            clear();
        else
            clearFocus();
        return;
    }
    QLineEdit::keyPressEvent(event);
}

void SearchField::focusInEvent(QFocusEvent *event)
{
    updateIcons(true);
    QLineEdit::focusInEvent(event);
}

void SearchField::focusOutEvent(QFocusEvent *event)
{
    updateIcons(false);
    QLineEdit::focusOutEvent(event);
}
