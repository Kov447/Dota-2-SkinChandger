#pragma once
#include <QWidget>

namespace d2cm {
class AppContext;

/// Base class of every navigation page.
class Page : public QWidget {
    Q_OBJECT
public:
    explicit Page(AppContext& ctx, QWidget* parent = nullptr) : QWidget(parent), m_ctx(ctx) {}
    /// Called each time the page becomes visible.
    virtual void onShown() {}

Q_SIGNALS:
    void navigateTo(int pageId);

protected:
    AppContext& m_ctx;
};

} // namespace d2cm
