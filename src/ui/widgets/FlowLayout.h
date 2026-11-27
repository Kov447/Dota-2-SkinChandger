#pragma once
#include <QLayout>
#include <QList>

namespace d2cm {

/// Wrapping layout for card grids (items flow left-to-right, then wrap).
class FlowLayout : public QLayout {
public:
    explicit FlowLayout(QWidget* parent = nullptr, int spacing = 14);
    ~FlowLayout() override;

    void addItem(QLayoutItem* item) override;
    int count() const override { return int(m_items.size()); }
    QLayoutItem* itemAt(int i) const override { return m_items.value(i); }
    QLayoutItem* takeAt(int i) override;
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return doLayout(QRect(0, 0, w, 0), true); }
    void setGeometry(const QRect& r) override;
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override;
    void clear();   ///< deletes all widgets

private:
    int doLayout(const QRect& r, bool testOnly) const;
    QList<QLayoutItem*> m_items;
    int m_spacing;
};

} // namespace d2cm
