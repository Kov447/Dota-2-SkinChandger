#pragma once
#include <QLabel>

namespace d2cm {

/// Pill-shaped coloured label for statuses.
class StatusBadge : public QLabel {
    Q_OBJECT
public:
    explicit StatusBadge(QWidget* parent = nullptr);
    StatusBadge(const QString& text, const QString& colorHex, QWidget* parent = nullptr);
    void set(const QString& text, const QString& colorHex);
};

} // namespace d2cm
