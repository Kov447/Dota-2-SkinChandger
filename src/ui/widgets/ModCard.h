#pragma once
#include "mods/ModLibrary.h"

#include <QFrame>

class QCheckBox;
class QLabel;
class QToolButton;

namespace d2cm {
class StatusBadge;

/// Card shown in catalog grids: cover, name, category, enable switch, favorite.
class ModCard : public QFrame {
    Q_OBJECT
public:
    ModCard(const ModRecord& rec, bool enabled, QWidget* parent = nullptr);
    QString modId() const { return m_id; }
    void setStatus(const QString& text, const QString& colorHex);
    QSize sizeHint() const override { return {236, 278}; }

    static QPixmap thumbnail(const ModRecord& rec, const QSize& size);

Q_SIGNALS:
    void enableToggled(const QString& id, bool enabled);
    void favoriteToggled(const QString& id, bool favorite);
    void openRequested(const QString& id);

protected:
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    QString m_id;
    bool m_favorite;
    QToolButton* m_fav;
    StatusBadge* m_status;
};

} // namespace d2cm
