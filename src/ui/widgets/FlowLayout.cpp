#include "FlowLayout.h"

#include <QWidget>

namespace d2cm {

FlowLayout::FlowLayout(QWidget* parent, int spacing) : QLayout(parent), m_spacing(spacing)
{
    setContentsMargins(0, 0, 0, 0);
}

FlowLayout::~FlowLayout()
{
    while (QLayoutItem* i = takeAt(0)) delete i;
}

void FlowLayout::addItem(QLayoutItem* item) { m_items.append(item); }

QLayoutItem* FlowLayout::takeAt(int i)
{
    return (i >= 0 && i < m_items.size()) ? m_items.takeAt(i) : nullptr;
}

void FlowLayout::clear()
{
    while (QLayoutItem* i = takeAt(0)) {
        if (QWidget* w = i->widget()) w->deleteLater();
        delete i;
    }
    invalidate();
}

void FlowLayout::setGeometry(const QRect& r)
{
    QLayout::setGeometry(r);
    doLayout(r, false);
}

QSize FlowLayout::minimumSize() const
{
    QSize s;
    for (const QLayoutItem* i : m_items) s = s.expandedTo(i->minimumSize());
    const QMargins m = contentsMargins();
    return s + QSize(m.left() + m.right(), m.top() + m.bottom());
}

int FlowLayout::doLayout(const QRect& rect, bool testOnly) const
{
    const QMargins m = contentsMargins();
    const QRect r = rect.adjusted(m.left(), m.top(), -m.right(), -m.bottom());
    if (m_items.isEmpty()) return m.top() + m.bottom();
    // Stretch items so each row fills the width evenly.
    const int itemW = m_items.first()->sizeHint().width();
    const int cols = std::max(1, (r.width() + m_spacing) / (itemW + m_spacing));
    const int w = (r.width() - (cols - 1) * m_spacing) / cols;
    int x = r.x(), y = r.y(), rowH = 0, col = 0;
    for (QLayoutItem* item : m_items) {
        const int h = item->hasHeightForWidth() ? item->heightForWidth(w) : item->sizeHint().height();
        if (col == cols) {
            col = 0;
            x = r.x();
            y += rowH + m_spacing;
            rowH = 0;
        }
        if (!testOnly) item->setGeometry(QRect(x, y, w, h));
        x += w + m_spacing;
        rowH = std::max(rowH, h);
        ++col;
    }
    return y + rowH - rect.y() + m.bottom();
}

} // namespace d2cm
