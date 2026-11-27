#pragma once
#include "mods/ModManifest.h"

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;

namespace d2cm {
class AppContext;
class CompareSlider;

/// Form to create/edit a mod's metadata (name, category, hero, ...).
class ModMetadataDialog : public QDialog {
    Q_OBJECT
public:
    ModMetadataDialog(AppContext& ctx, const ModManifest& m, bool allowIdEdit, QWidget* parent = nullptr);
    ModManifest manifest() const;

private:
    ModManifest m_base;
    QLineEdit *m_id, *m_name, *m_version, *m_author, *m_gameVersion, *m_tags;
    QComboBox *m_category, *m_hero;
    QPlainTextEdit* m_desc;
};

/// Dedicated information page for one mod.
class ModDetailsDialog : public QDialog {
    Q_OBJECT
public:
    ModDetailsDialog(AppContext& ctx, const QString& modId, QWidget* parent = nullptr);

private:
    void load();
    AppContext& m_ctx;
    QString m_id;
    QWidget* m_content = nullptr;
};

} // namespace d2cm
