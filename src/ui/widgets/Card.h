#pragma once
#include <QFrame>

class QLabel;
class QVBoxLayout;
class QPushButton;
class QLayout;

namespace d2cm {

/// Rounded surface with an optional title row. Content goes into body().
class Card : public QFrame {
    Q_OBJECT
public:
    explicit Card(const QString& title = {}, QWidget* parent = nullptr);
    QVBoxLayout* body() const { return m_body; }
    void setTitle(const QString& t);
    /// Adds a widget to the right side of the title row.
    void addHeaderWidget(QWidget* w);

private:
    QLabel* m_title;
    QWidget* m_header;
    QVBoxLayout* m_body;
};

/// Big value + caption tile used on the dashboard and benchmark pages.
class StatTile : public QFrame {
    Q_OBJECT
public:
    StatTile(const QString& label, const QString& value = QStringLiteral("—"), QWidget* parent = nullptr);
    void setValue(const QString& v, const QString& colorHex = {});
    void setCaption(const QString& c);

private:
    QLabel* m_value;
    QLabel* m_label;
    QLabel* m_caption;
};

/// Helpers for consistent page layout.
namespace Ui {
QLabel* title(const QString& text, QWidget* parent = nullptr);
QLabel* sectionTitle(const QString& text, QWidget* parent = nullptr);
QLabel* muted(const QString& text, QWidget* parent = nullptr, bool wrap = true);
QLabel* hint(const QString& text, QWidget* parent = nullptr);
QFrame* banner(const QString& text, const QString& objectName = QStringLiteral("Banner"), QWidget* parent = nullptr);
QPushButton* primary(const QString& text, QWidget* parent = nullptr);
/// Builds the standard page frame (title, subtitle, scrollable content) on
/// @p page and returns the content layout.
QVBoxLayout* scaffold(QWidget* page, const QString& title, const QString& subtitle, bool scroll = true);
/// Clears every item (and widget) from a layout.
void clearLayout(QLayout* l);
}

} // namespace d2cm
