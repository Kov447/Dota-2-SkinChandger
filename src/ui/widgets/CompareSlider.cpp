#include "CompareSlider.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>

namespace d2cm {

CompareSlider::CompareSlider(QWidget* parent) : QWidget(parent)
{
    setMinimumSize(320, 200);
    setCursor(Qt::SplitHCursor);
}

void CompareSlider::setImages(const QPixmap& before, const QPixmap& after)
{
    m_before = before;
    m_after = after;
    m_single = false;
    setCursor(Qt::SplitHCursor);
    update();
}

void CompareSlider::setLabels(const QString& b, const QString& a)
{
    m_lb = b;
    m_la = a;
    update();
}

void CompareSlider::setSingle(const QPixmap& img)
{
    m_after = img;
    m_before = QPixmap();
    m_single = true;
    setCursor(Qt::ArrowCursor);
    update();
}

QRectF CompareSlider::targetRect() const
{
    const QPixmap& ref = m_after.isNull() ? m_before : m_after;
    if (ref.isNull()) return {};
    QSizeF s = ref.size() / ref.devicePixelRatio();
    s.scale(QSizeF(size()), Qt::KeepAspectRatio);
    return QRectF(QPointF((width() - s.width()) / 2, (height() - s.height()) / 2), s);
}

void CompareSlider::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(rect()), 12, 12);
    p.fillPath(clip, QColor(0x12, 0x15, 0x1c));
    p.setClipPath(clip);

    const QRectF r = targetRect();
    if (r.isEmpty()) {
        p.setPen(QColor(0x8b, 0x93, 0xa7));
        p.drawText(rect().adjusted(20, 20, -20, -20), Qt::AlignCenter | Qt::TextWordWrap, m_empty);
        return;
    }
    if (m_single || m_before.isNull() || m_after.isNull()) {
        p.drawPixmap(r, m_after.isNull() ? m_before : m_after, QRectF());
        return;
    }
    const double x = r.left() + r.width() * m_split;
    p.save();
    p.setClipRect(QRectF(r.left(), r.top(), x - r.left(), r.height()), Qt::IntersectClip);
    p.drawPixmap(r, m_before, QRectF());
    p.restore();
    p.save();
    p.setClipRect(QRectF(x, r.top(), r.right() - x, r.height()), Qt::IntersectClip);
    p.drawPixmap(r, m_after, QRectF());
    p.restore();

    p.setPen(QPen(Qt::white, 2));
    p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
    p.setBrush(QColor(0xf0, 0x4a, 0x3c));
    p.drawEllipse(QPointF(x, r.center().y()), 14, 14);
    p.setPen(QPen(Qt::white, 2));
    const double cy = r.center().y();
    p.drawLine(QPointF(x - 6, cy), QPointF(x - 2, cy - 4)); p.drawLine(QPointF(x - 6, cy), QPointF(x - 2, cy + 4));
    p.drawLine(QPointF(x + 6, cy), QPointF(x + 2, cy - 4)); p.drawLine(QPointF(x + 6, cy), QPointF(x + 2, cy + 4));

    auto tag = [&](const QString& t, bool left) {
        if (t.isEmpty()) return;
        const int w = p.fontMetrics().horizontalAdvance(t) + 18;
        const QRectF box(left ? r.left() + 10 : r.right() - w - 10, r.top() + 10, w, 24);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 150));
        p.drawRoundedRect(box, 12, 12);
        p.setPen(Qt::white);
        p.drawText(box, Qt::AlignCenter, t);
    };
    tag(m_lb, true);
    tag(m_la, false);
}

void CompareSlider::mousePressEvent(QMouseEvent* e) { mouseMoveEvent(e); }

void CompareSlider::mouseMoveEvent(QMouseEvent* e)
{
    if (m_single || !(e->buttons() & Qt::LeftButton)) return;
    const QRectF r = targetRect();
    if (r.isEmpty()) return;
    m_split = std::clamp((e->position().x() - r.left()) / r.width(), 0.0, 1.0);
    update();
}

} // namespace d2cm
