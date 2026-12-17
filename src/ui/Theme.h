#pragma once

#include <QColor>
#include <QFont>
#include <QPixmap>
#include <QString>
#include <QVariantMap>

class QPainter;
class QRectF;

/**
 * Paleta y utilidades visuales compartidas por los widgets.
 *
 * Sustituye al singleton QML Theme.qml. No contiene estado de la aplicación:
 * solo colores, tipografías y el tintado de los iconos SVG.
 */
namespace Theme {

// Paleta Breeze Dark de KDE Plasma: superficies neutras, poco contraste entre
// niveles y el azul de selección de Breeze como único color de marca.
inline const QColor Bg{QStringLiteral("#1b1e20")};
inline const QColor BgSoft{QStringLiteral("#202427")};
inline const QColor Surface{QStringLiteral("#232629")};
inline const QColor SurfaceRaised{QStringLiteral("#2f3437")};
inline const QColor SurfaceHover{QStringLiteral("#363b3f")};
inline const QColor SurfaceActive{QStringLiteral("#3b4045")};
inline const QColor Border{QStringLiteral("#3b4045")};
inline const QColor BorderSoft{QStringLiteral("#2c3033")};

inline const QColor Text{QStringLiteral("#eff0f1")};
inline const QColor TextSecondary{QStringLiteral("#bdc3c7")};
inline const QColor Muted{QStringLiteral("#7f8c8d")};
inline const QColor Faint{QStringLiteral("#5f6569")};

inline const QColor Accent{QStringLiteral("#3daee9")};
inline const QColor AccentHover{QStringLiteral("#4cb8ef")};
inline const QColor Green{QStringLiteral("#27ae60")};
inline const QColor Yellow{QStringLiteral("#f67400")};
inline const QColor Red{QStringLiteral("#da4453")};

inline constexpr int Radius = 6;
inline constexpr int RadiusSmall = 4;
inline constexpr int RadiusTiny = 3;
inline constexpr int Spacing = 16;
inline constexpr int SidebarWidth = 264;
inline constexpr int TopbarHeight = 64;

QColor alpha(const QColor &color, qreal opacityWanted);

QFont font(int pixelSize, int weight = QFont::Normal);
QFont displayFont(int pixelSize, int weight = QFont::DemiBold);

/** Pixmap de un icono SVG tintado con `color`. Se cachea por nombre, color, tamaño y DPR. */
QPixmap iconPixmap(const QString &name, const QColor &color, int size, qreal devicePixelRatio);

QString formatCount(int count, const QString &singular, const QString &plural);

QColor channelColor(const QVariantMap &channel);

/** Dibuja la insignia redondeada de un canal (logo remoto o nombre corto). */
void paintChannelBadge(QPainter &painter, const QRectF &rect, const QVariantMap &channel,
                       bool showImage = true);

} // namespace Theme
