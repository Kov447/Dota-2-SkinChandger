#include "StatusBadge.h"

#include <QColor>

namespace d2cm {

StatusBadge::StatusBadge(QWidget* parent) : QLabel(parent) { setAlignment(Qt::AlignCenter); }

StatusBadge::StatusBadge(const QString& text, const QString& colorHex, QWidget* parent) : QLabel(parent)
{
    setAlignment(Qt::AlignCenter);
    set(text, colorHex);
}

void StatusBadge::set(const QString& text, const QString& colorHex)
{
    setText(text);
    const QColor c(colorHex);
    setStyleSheet(QStringLiteral("QLabel{color:%1;background:rgba(%2,%3,%4,0.14);border:1px solid rgba(%2,%3,%4,0.45);"
                                 "border-radius:10px;padding:2px 9px;font-size:8.5pt;font-weight:600;}")
                      .arg(colorHex).arg(c.red()).arg(c.green()).arg(c.blue()));
}

} // namespace d2cm
