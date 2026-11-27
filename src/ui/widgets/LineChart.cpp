#include "LineChart.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

namespace d2cm {

LineChart::LineChart(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumHeight(140);
    setAttribute(Qt::WA_OpaquePaintEvent, false);
}

void LineChart::setSeries(const QVector<Series>& s) { m_series = s; update(); }

void LineChart::setSeriesValues(int i, const QVector<double>& v)
{
    if (i >= 0 && i < m_series.size()) { m_series[i].values = v; update(); }
}

void LineChart::appendValue(int i, double v, int maxPoints)
{
    if (i < 0 || i >= m_series.size()) return;
    auto& vals = m_series[i].values;
    vals << v;
    while (vals.size() > maxPoints) vals.removeFirst();
    update();
}

void LineChart::setYRange(double min, double max) { m_min = min; m_max = max; update(); }

void LineChart::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF area = QRectF(rect()).adjusted(46, 12, -12, -26);
    const QColor grid(0x22, 0x27, 0x34), label(0x8b, 0x93, 0xa7);

    int maxLen = 0;
    double lo = 1e300, hi = -1e300;
    for (const auto& s : m_series) {
        maxLen = std::max(maxLen, int(s.values.size()));
        for (double v : s.values) { lo = std::min(lo, v); hi = std::max(hi, v); }
    }
    if (maxLen < 2) {
        p.setPen(label);
        p.drawText(rect(), Qt::AlignCenter, m_empty);
        return;
    }
    if (m_max > m_min) { lo = m_min; hi = m_max; }
    else {
        const double pad = (hi - lo) * 0.1 + 1e-6;
        lo = std::max(0.0, lo - pad);
        hi = hi + pad;
    }
    // Nice tick spacing
    const double raw = (hi - lo) / 4.0;
    const double mag = std::pow(10.0, std::floor(std::log10(std::max(raw, 1e-9))));
    const double step = (raw / mag < 2 ? 2 : raw / mag < 5 ? 5 : 10) * mag;
    lo = std::floor(lo / step) * step;
    hi = std::ceil(hi / step) * step;
    if (hi <= lo) hi = lo + step;

    auto yOf = [&](double v) { return area.bottom() - (v - lo) / (hi - lo) * area.height(); };
    auto xOf = [&](int i, int n) { return area.left() + (n <= 1 ? 0 : double(i) / (n - 1) * area.width()); };

    QFont f = font();
    f.setPointSizeF(8);
    p.setFont(f);
    for (double v = lo; v <= hi + step / 2; v += step) {
        const double y = yOf(v);
        p.setPen(QPen(grid, 1, Qt::DashLine));
        p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
        p.setPen(label);
        p.drawText(QRectF(0, y - 8, 42, 16), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(v, 'f', step < 1 ? 1 : 0) + m_unit);
    }
    if (!m_xLabels.isEmpty()) {
        const int n = int(m_xLabels.size());
        const int every = std::max(1, n / 6);
        for (int i = 0; i < n; i += every)
            p.drawText(QRectF(xOf(i, n) - 40, area.bottom() + 6, 80, 16), Qt::AlignCenter, m_xLabels[i]);
    }

    for (const auto& s : m_series) {
        const int n = int(s.values.size());
        if (n < 2) continue;
        // Decimate to the pixel width for large series.
        const int maxPts = std::max(2, int(area.width()));
        QPainterPath line;
        if (n > maxPts * 2) {
            const double per = double(n) / maxPts;
            for (int px = 0; px < maxPts; ++px) {
                const int a = int(px * per), b = std::min(n, int((px + 1) * per));
                double mx = s.values[a];
                for (int k = a; k < b; ++k) mx = std::max(mx, s.values[k]);
                const QPointF pt(area.left() + double(px) / (maxPts - 1) * area.width(), yOf(std::clamp(mx, lo, hi)));
                if (px == 0) line.moveTo(pt); else line.lineTo(pt);
            }
        } else {
            for (int i = 0; i < n; ++i) {
                const QPointF pt(xOf(i, n), yOf(std::clamp(s.values[i], lo, hi)));
                if (i == 0) line.moveTo(pt); else line.lineTo(pt);
            }
        }
        if (s.fill) {
            QPainterPath fill = line;
            fill.lineTo(area.right(), area.bottom());
            fill.lineTo(area.left(), area.bottom());
            fill.closeSubpath();
            QLinearGradient g(area.topLeft(), area.bottomLeft());
            QColor c = s.color;
            c.setAlpha(70);
            g.setColorAt(0, c);
            c.setAlpha(0);
            g.setColorAt(1, c);
            p.fillPath(fill, g);
        }
        p.setPen(QPen(s.color, 2));
        p.drawPath(line);
    }

    // Legend
    int lx = int(area.left()) + 4;
    for (const auto& s : m_series) {
        if (s.name.isEmpty()) continue;
        p.setPen(Qt::NoPen);
        p.setBrush(s.color);
        p.drawRoundedRect(QRectF(lx, area.top() + 2, 10, 10), 3, 3);
        p.setPen(QColor(0xe8, 0xea, 0xf1));
        QString txt = s.name;
        if (!s.values.isEmpty()) txt += QStringLiteral(" %1%2").arg(s.values.last(), 0, 'f', 1).arg(m_unit);
        p.drawText(QPointF(lx + 14, area.top() + 11), txt);
        lx += p.fontMetrics().horizontalAdvance(txt) + 28;
    }

    // Hover crosshair
    if (m_hoverX >= area.left() && m_hoverX <= area.right()) {
        p.setPen(QPen(QColor(255, 255, 255, 60), 1));
        p.drawLine(QPointF(m_hoverX, area.top()), QPointF(m_hoverX, area.bottom()));
        int ty = int(area.top()) + 20;
        for (const auto& s : m_series) {
            const int n = int(s.values.size());
            if (n < 2) continue;
            const int idx = std::clamp(int(std::round((m_hoverX - area.left()) / area.width() * (n - 1))), 0, n - 1);
            const QString t = QStringLiteral("%1%2").arg(s.values[idx], 0, 'f', 2).arg(m_unit);
            const QRectF box(m_hoverX + 6, ty, p.fontMetrics().horizontalAdvance(t) + 12, 18);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x1a, 0x1e, 0x29, 230));
            p.drawRoundedRect(box, 5, 5);
            p.setPen(s.color);
            p.drawText(box, Qt::AlignCenter, t);
            ty += 22;
        }
    }
}

void LineChart::mouseMoveEvent(QMouseEvent* e)
{
    m_hoverX = int(e->position().x());
    update();
}

void LineChart::leaveEvent(QEvent*)
{
    m_hoverX = -1;
    update();
}

} // namespace d2cm
