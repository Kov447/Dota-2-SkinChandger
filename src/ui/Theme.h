#pragma once
#include <QColor>
#include <QString>

class QApplication;

namespace d2cm::Theme {

// Design tokens (dark premium palette).
inline const QColor kBg{0x0b, 0x0d, 0x12};
inline const QColor kSurface{0x13, 0x16, 0x1e};
inline const QColor kSurface2{0x1a, 0x1e, 0x29};
inline const QColor kSurface3{0x22, 0x27, 0x34};
inline const QColor kBorder{0x26, 0x2b, 0x3a};
inline const QColor kText{0xe8, 0xea, 0xf1};
inline const QColor kMuted{0x8b, 0x93, 0xa7};
inline const QColor kAccent{0xf0, 0x4a, 0x3c};     // ember red
inline const QColor kAccent2{0xff, 0x8a, 0x3d};    // ember orange
inline const QColor kGold{0xd8, 0xb2, 0x5e};
inline const QColor kGood{0x3e, 0xcf, 0x8e};
inline const QColor kWarn{0xf5, 0xa5, 0x24};
inline const QColor kBad{0xf4, 0x3f, 0x5e};
inline const QColor kInfo{0x5b, 0x9c, 0xff};

void apply(QApplication& app);
QString styleSheet();

} // namespace d2cm::Theme
