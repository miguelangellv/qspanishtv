#include "ui/Toast.h"

#include "ui/Theme.h"

#include <QFontMetrics>
#include <QGraphicsOpacityEffect>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>

Toast::Toast(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);

    m_effect = new QGraphicsOpacityEffect(this);
    m_effect->setOpacity(0.0);
    setGraphicsEffect(m_effect);

    m_animation = new QPropertyAnimation(m_effect, "opacity", this);
    m_animation->setDuration(160);
    m_animation->setEasingCurve(QEasingCurve::OutCubic);

    m_timer.setSingleShot(true);
    m_timer.setInterval(3400);
    connect(&m_timer, &QTimer::timeout, this, [this] { fadeTo(0.0, true); });

    hide();
}

void Toast::showMessage(const QString &message, Tone tone)
{
    if (message.isEmpty())
        return;

    m_message = message;
    m_tone = tone;

    const QFont labelFont = Theme::font(12, QFont::Medium);
    const QFontMetrics metrics(labelFont);
    const int textWidth = qMin(520, metrics.horizontalAdvance(message));
    resize(qMax(230, textWidth + 66), 50);

    show();
    raise();
    fadeTo(1.0, false);
    m_timer.start();
}

QSize Toast::sizeHint() const
{
    const QFontMetrics metrics(Theme::font(12, QFont::Medium));
    return {qMax(230, qMin(620, metrics.horizontalAdvance(m_message) + 66)), 50};
}

QColor Toast::toneColor() const
{
    switch (m_tone) {
    case Tone::Success:
        return Theme::Green;
    case Tone::Error:
        return Theme::Red;
    case Tone::Info:
        break;
    }
    return Theme::Accent;
}

QString Toast::toneIcon() const
{
    switch (m_tone) {
    case Tone::Success:
        return QStringLiteral("check");
    case Tone::Error:
        return QStringLiteral("warning");
    case Tone::Info:
        break;
    }
    return QStringLiteral("info");
}

void Toast::fadeTo(qreal opacity, bool hideAfter)
{
    m_animation->stop();
    m_animation->setStartValue(m_effect->opacity());
    m_animation->setEndValue(opacity);
    if (hideAfter) {
        disconnect(m_animation, &QPropertyAnimation::finished, this, nullptr);
        connect(m_animation, &QPropertyAnimation::finished, this, [this] {
            if (qFuzzyIsNull(m_effect->opacity()))
                hide();
        });
    }
    m_animation->start();
}

void Toast::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QColor tone = toneColor();
    const QRectF area = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

    painter.setPen(QPen(Theme::alpha(tone, 0.45), 1.0));
    painter.setBrush(Theme::SurfaceRaised);
    painter.drawRoundedRect(area, Theme::Radius, Theme::Radius);

    const QRectF iconArea(16, 11, 28, 28);
    QPainterPath iconPath;
    iconPath.addRoundedRect(iconArea, Theme::RadiusSmall, Theme::RadiusSmall);
    painter.fillPath(iconPath, Theme::alpha(tone, 0.16));

    const QPixmap icon = Theme::iconPixmap(toneIcon(), tone, 15, devicePixelRatioF());
    if (!icon.isNull())
        painter.drawPixmap(QRectF(22.5, 17.5, 15, 15), icon, QRectF(icon.rect()));

    QFont labelFont = Theme::font(12, QFont::Medium);
    painter.setFont(labelFont);
    painter.setPen(Theme::Text);

    const QFontMetrics metrics(labelFont);
    const int available = width() - 66 - 8;
    const QString text = metrics.elidedText(m_message, Qt::ElideRight, available);
    painter.drawText(QRect(54, 0, available, height()), Qt::AlignLeft | Qt::AlignVCenter, text);
}
