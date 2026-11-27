#include "Icons.h"
#include "mods/ModTypes.h"

#include <QCryptographicHash>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

namespace d2cm::Icons {

namespace {

void draw(QPainter& p, const QString& n, qreal s)
{
    // All glyphs are drawn on an s x s canvas with a 2px-equivalent stroke.
    const qreal u = s / 24.0;
    auto R = [u](qreal x, qreal y, qreal w, qreal h) { return QRectF(x * u, y * u, w * u, h * u); };
    auto P = [u](qreal x, qreal y) { return QPointF(x * u, y * u); };
    QPainterPath path;

    if (n == QLatin1String("dashboard")) {
        p.drawRoundedRect(R(3, 3, 7.5, 9), 2 * u, 2 * u);
        p.drawRoundedRect(R(13.5, 3, 7.5, 5.5), 2 * u, 2 * u);
        p.drawRoundedRect(R(13.5, 11.5, 7.5, 9.5), 2 * u, 2 * u);
        p.drawRoundedRect(R(3, 15, 7.5, 6), 2 * u, 2 * u);
    } else if (n == QLatin1String("cosmetics")) {
        path.moveTo(P(6, 3)); path.lineTo(P(18, 3)); path.lineTo(P(22, 9)); path.lineTo(P(12, 21));
        path.lineTo(P(2, 9)); path.closeSubpath();
        p.drawPath(path);
        p.drawLine(P(2, 9), P(22, 9));
        p.drawLine(P(9, 3), P(12, 21)); p.drawLine(P(15, 3), P(12, 21));
    } else if (n == QLatin1String("heroes")) {
        path.moveTo(P(12, 2.5)); path.lineTo(P(20, 5.5)); path.lineTo(P(20, 11));
        path.cubicTo(P(20, 16), P(16.5, 19.5), P(12, 21.5));
        path.cubicTo(P(7.5, 19.5), P(4, 16), P(4, 11)); path.lineTo(P(4, 5.5)); path.closeSubpath();
        p.drawPath(path);
        p.drawLine(P(12, 7), P(12, 17)); p.drawLine(P(8.5, 10.5), P(15.5, 10.5));
    } else if (n == QLatin1String("weather")) {
        path.moveTo(P(7, 16)); path.cubicTo(P(3, 16), P(3, 10), P(7.5, 10));
        path.cubicTo(P(8, 6), P(14.5, 5), P(16, 9)); path.cubicTo(P(20.5, 8.5), P(21.5, 16), P(17, 16));
        path.closeSubpath();
        p.drawPath(path);
        p.drawLine(P(8, 19), P(7, 21.5)); p.drawLine(P(12, 19), P(11, 21.5)); p.drawLine(P(16, 19), P(15, 21.5));
    } else if (n == QLatin1String("terrain")) {
        path.moveTo(P(2, 20)); path.lineTo(P(9, 8)); path.lineTo(P(13, 14)); path.lineTo(P(16, 10));
        path.lineTo(P(22, 20)); path.closeSubpath();
        p.drawPath(path);
        p.drawEllipse(P(17.5, 5), 2 * u, 2 * u);
    } else if (n == QLatin1String("preview")) {
        path.moveTo(P(2, 12)); path.cubicTo(P(6, 5), P(18, 5), P(22, 12));
        path.cubicTo(P(18, 19), P(6, 19), P(2, 12));
        p.drawPath(path);
        p.drawEllipse(P(12, 12), 3.2 * u, 3.2 * u);
    } else if (n == QLatin1String("performance")) {
        path.moveTo(P(13, 2)); path.lineTo(P(5, 13.5)); path.lineTo(P(11.5, 13.5)); path.lineTo(P(10.5, 22));
        path.lineTo(P(19, 10)); path.lineTo(P(12.5, 10)); path.closeSubpath();
        p.drawPath(path);
    } else if (n == QLatin1String("benchmark")) {
        p.drawLine(P(3, 21), P(21, 21));
        p.drawRoundedRect(R(5, 12, 3, 7), u, u);
        p.drawRoundedRect(R(10.5, 7, 3, 12), u, u);
        p.drawRoundedRect(R(16, 3, 3, 16), u, u);
    } else if (n == QLatin1String("vpk")) {
        path.moveTo(P(12, 2.5)); path.lineTo(P(21, 7)); path.lineTo(P(21, 17)); path.lineTo(P(12, 21.5));
        path.lineTo(P(3, 17)); path.lineTo(P(3, 7)); path.closeSubpath();
        p.drawPath(path);
        p.drawLine(P(3, 7), P(12, 11.5)); p.drawLine(P(21, 7), P(12, 11.5)); p.drawLine(P(12, 11.5), P(12, 21.5));
    } else if (n == QLatin1String("compat")) {
        path.moveTo(P(12, 2.5)); path.lineTo(P(20, 5.5)); path.lineTo(P(20, 11));
        path.cubicTo(P(20, 16), P(16.5, 19.5), P(12, 21.5));
        path.cubicTo(P(7.5, 19.5), P(4, 16), P(4, 11)); path.lineTo(P(4, 5.5)); path.closeSubpath();
        p.drawPath(path);
        QPainterPath c; c.moveTo(P(8.5, 12)); c.lineTo(P(11, 14.5)); c.lineTo(P(15.5, 9.5));
        p.drawPath(c);
    } else if (n == QLatin1String("profiles")) {
        p.drawEllipse(P(9, 8), 3.5 * u, 3.5 * u);
        QPainterPath b; b.moveTo(P(2.5, 20)); b.cubicTo(P(3, 14), P(15, 14), P(15.5, 20)); p.drawPath(b);
        p.drawEllipse(P(17, 7.5), 2.6 * u, 2.6 * u);
        QPainterPath b2; b2.moveTo(P(17, 13)); b2.cubicTo(P(20, 13), P(21.5, 15.5), P(21.5, 19)); p.drawPath(b2);
    } else if (n == QLatin1String("settings")) {
        for (int i = 0; i < 8; ++i) {
            const qreal a = i * M_PI / 4;
            p.drawLine(P(12 + 6.5 * qCos(a), 12 + 6.5 * qSin(a)), P(12 + 9.5 * qCos(a), 12 + 9.5 * qSin(a)));
        }
        p.drawEllipse(P(12, 12), 6.5 * u, 6.5 * u);
        p.drawEllipse(P(12, 12), 2.5 * u, 2.5 * u);
    } else if (n == QLatin1String("star") || n == QLatin1String("star-filled")) {
        for (int i = 0; i < 10; ++i) {
            const qreal a = -M_PI / 2 + i * M_PI / 5;
            const qreal r = (i % 2 == 0) ? 9.5 : 4.2;
            const QPointF pt = P(12 + r * qCos(a), 12.5 + r * qSin(a));
            if (i == 0) path.moveTo(pt); else path.lineTo(pt);
        }
        path.closeSubpath();
        if (n == QLatin1String("star-filled")) p.fillPath(path, p.pen().color());
        p.drawPath(path);
    } else if (n == QLatin1String("import")) {
        p.drawLine(P(12, 3), P(12, 15));
        QPainterPath a; a.moveTo(P(7, 10)); a.lineTo(P(12, 15)); a.lineTo(P(17, 10)); p.drawPath(a);
        QPainterPath t; t.moveTo(P(4, 15)); t.lineTo(P(4, 20)); t.lineTo(P(20, 20)); t.lineTo(P(20, 15)); p.drawPath(t);
    } else if (n == QLatin1String("export")) {
        p.drawLine(P(12, 15), P(12, 3));
        QPainterPath a; a.moveTo(P(7, 8)); a.lineTo(P(12, 3)); a.lineTo(P(17, 8)); p.drawPath(a);
        QPainterPath t; t.moveTo(P(4, 15)); t.lineTo(P(4, 20)); t.lineTo(P(20, 20)); t.lineTo(P(20, 15)); p.drawPath(t);
    } else if (n == QLatin1String("search")) {
        p.drawEllipse(P(10.5, 10.5), 6.5 * u, 6.5 * u);
        p.drawLine(P(15.5, 15.5), P(21, 21));
    } else if (n == QLatin1String("check")) {
        path.moveTo(P(4, 12.5)); path.lineTo(P(9.5, 18)); path.lineTo(P(20, 6.5));
        p.drawPath(path);
    } else if (n == QLatin1String("warning")) {
        path.moveTo(P(12, 3)); path.lineTo(P(22, 20.5)); path.lineTo(P(2, 20.5)); path.closeSubpath();
        p.drawPath(path);
        p.drawLine(P(12, 9.5), P(12, 14.5)); p.drawPoint(P(12, 17.5));
    } else if (n == QLatin1String("refresh")) {
        p.drawArc(R(4, 4, 16, 16), 30 * 16, 300 * 16);
        QPainterPath a; a.moveTo(P(19.5, 3.5)); a.lineTo(P(19.5, 8.5)); a.lineTo(P(14.5, 8.5)); p.drawPath(a);
    } else if (n == QLatin1String("trash")) {
        p.drawLine(P(3.5, 6), P(20.5, 6));
        p.drawLine(P(9, 6), P(10, 3)); p.drawLine(P(10, 3), P(14, 3)); p.drawLine(P(14, 3), P(15, 6));
        p.drawRoundedRect(R(5.5, 6, 13, 15), 2 * u, 2 * u);
        p.drawLine(P(10, 10), P(10, 17)); p.drawLine(P(14, 10), P(14, 17));
    } else if (n == QLatin1String("play")) {
        path.moveTo(P(7, 4)); path.lineTo(P(20, 12)); path.lineTo(P(7, 20)); path.closeSubpath();
        p.fillPath(path, p.pen().color());
    } else if (n == QLatin1String("logo")) {
        QPainterPath d;
        d.moveTo(P(12, 1.5)); d.lineTo(P(22.5, 12)); d.lineTo(P(12, 22.5)); d.lineTo(P(1.5, 12)); d.closeSubpath();
        QLinearGradient g(P(0, 0), P(24, 24));
        g.setColorAt(0, QColor(0xf0, 0x4a, 0x3c));
        g.setColorAt(1, QColor(0xff, 0x9a, 0x3d));
        p.fillPath(d, g);
        QPen w(Qt::white, 2.2 * u, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(w);
        QPainterPath z; z.moveTo(P(8, 8)); z.lineTo(P(16, 8)); z.lineTo(P(8, 16)); z.lineTo(P(16, 16));
        p.drawPath(z);
    } else {
        p.drawEllipse(P(12, 12), 8 * u, 8 * u);
    }
}

} // namespace

QPixmap pixmap(const QString& name, const QColor& color, int size)
{
    const qreal dpr = 2.0;
    QPixmap pm(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color, qMax(1.4, size / 12.0), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    draw(p, name, size);
    return pm;
}

QIcon icon(const QString& name, const QColor& color, int size)
{
    return QIcon(pixmap(name, color, size));
}

QIcon navIcon(const QString& name)
{
    QIcon i;
    i.addPixmap(pixmap(name, QColor(0xaa, 0xb1, 0xc3), 20), QIcon::Normal, QIcon::Off);
    i.addPixmap(pixmap(name, QColor(0xff, 0x8a, 0x6d), 20), QIcon::Normal, QIcon::On);
    i.addPixmap(pixmap(name, QColor(0xff, 0xff, 0xff), 20), QIcon::Active, QIcon::Off);
    return i;
}

QPixmap coverArt(const QString& seed, const QString& categoryIcon, const QSize& size)
{
    const QByteArray h = QCryptographicHash::hash(seed.toUtf8(), QCryptographicHash::Md5);
    const int hue = (quint8(h[0]) * 360) / 256;
    const qreal dpr = 2.0;
    QPixmap pm(size * dpr);
    pm.setDevicePixelRatio(dpr);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, size.width(), size.height());
    g.setColorAt(0, QColor::fromHsv(hue, 150, 90));
    g.setColorAt(1, QColor::fromHsv((hue + 40) % 360, 170, 35));
    p.fillRect(QRect(QPoint(0, 0), size), g);
    // Soft diagonal light streaks
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 4; ++i) {
        p.setBrush(QColor(255, 255, 255, 10 + i * 4));
        const int off = (quint8(h[i + 1]) % 60) + i * 40;
        QPolygon poly({QPoint(off, size.height()), QPoint(off + 40, size.height()),
                       QPoint(off + 40 + size.height(), 0), QPoint(off + size.height(), 0)});
        p.drawPolygon(poly);
    }
    const int glyph = qMin(size.width(), size.height()) / 3;
    p.drawPixmap(QPoint((size.width() - glyph) / 2, (size.height() - glyph) / 2),
                 pixmap(categoryIcon, QColor(255, 255, 255, 200), glyph));
    return pm;
}

QString iconForCategory(const QString& id)
{
    switch (ModTypes::groupOf(id)) {
    case ModGroup::Heroes: return QStringLiteral("heroes");
    case ModGroup::Environment:
        return (id == QLatin1String("weather") || id == QLatin1String("ambient")) ? QStringLiteral("weather")
                                                                                  : QStringLiteral("terrain");
    case ModGroup::Other: return QStringLiteral("cosmetics");
    }
    return QStringLiteral("cosmetics");
}

} // namespace d2cm::Icons
