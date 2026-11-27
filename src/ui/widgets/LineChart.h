#pragma once
#include <QColor>
#include <QVector>
#include <QWidget>

namespace d2cm {

/// Lightweight multi-series line chart drawn with QPainter.
/// Used for live CPU/GPU/RAM monitoring, frame-time graphs and FPS history.
class LineChart : public QWidget {
    Q_OBJECT
public:
    struct Series {
        QString name;
        QColor color;
        QVector<double> values;
        bool fill = true;
    };

    explicit LineChart(QWidget* parent = nullptr);

    void setSeries(const QVector<Series>& s);
    void setSeriesValues(int index, const QVector<double>& v);
    /// Appends a value to a rolling series (keeps at most @p maxPoints).
    void appendValue(int index, double v, int maxPoints = 120);
    void setYRange(double min, double max);   ///< fixed range; max <= min = auto
    void setUnit(const QString& unit) { m_unit = unit; update(); }
    void setXLabels(const QStringList& labels) { m_xLabels = labels; update(); }
    void setEmptyText(const QString& t) { m_empty = t; update(); }
    void addSeries(const Series& s) { m_series << s; update(); }
    int seriesCount() const { return int(m_series.size()); }

    QSize sizeHint() const override { return {480, 220}; }
    QSize minimumSizeHint() const override { return {200, 120}; }

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    QVector<Series> m_series;
    double m_min = 0, m_max = 0;
    QString m_unit, m_empty;
    QStringList m_xLabels;
    int m_hoverX = -1;
};

} // namespace d2cm
