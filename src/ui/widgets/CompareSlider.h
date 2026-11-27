#pragma once
#include <QPixmap>
#include <QWidget>

namespace d2cm {

/// Before/after image comparison with a draggable divider.
class CompareSlider : public QWidget {
    Q_OBJECT
public:
    explicit CompareSlider(QWidget* parent = nullptr);
    void setImages(const QPixmap& before, const QPixmap& after);
    void setLabels(const QString& before, const QString& after);
    void setSingle(const QPixmap& img);   ///< shows one image without divider
    void setEmptyText(const QString& t) { m_empty = t; update(); }

    QSize sizeHint() const override { return {640, 360}; }

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;

private:
    QRectF targetRect() const;
    QPixmap m_before, m_after;
    QString m_lb, m_la, m_empty;
    double m_split = 0.5;
    bool m_single = false;
};

} // namespace d2cm
