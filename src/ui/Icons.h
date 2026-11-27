#pragma once
#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QString>

namespace d2cm::Icons {

/// Custom vector icons drawn with QPainter (no external assets needed).
/// Names: dashboard, cosmetics, heroes, weather, terrain, preview, performance,
/// benchmark, vpk, compat, profiles, settings, star, star-filled, import,
/// export, search, check, warning, refresh, trash, play, logo.
QIcon icon(const QString& name, const QColor& color = QColor(0xaa, 0xb1, 0xc3), int size = 20);
QIcon navIcon(const QString& name);   ///< normal + checked (white) states
QPixmap pixmap(const QString& name, const QColor& color, int size);

/// Generated cover art for mods without preview images: gradient keyed by
/// category with the category glyph. Pure decoration, generated locally.
QPixmap coverArt(const QString& seed, const QString& categoryIcon, const QSize& size);

/// Glyph name used for a mod category id.
QString iconForCategory(const QString& categoryId);

} // namespace d2cm::Icons
