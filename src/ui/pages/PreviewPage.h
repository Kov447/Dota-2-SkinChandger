#pragma once
#include "ui/widgets/Page.h"

class QComboBox;
class QLabel;
class QListWidget;
class QTabWidget;

namespace d2cm {
class CompareSlider;

/// Image-based live preview: original vs modified comparison, gallery and a
/// combined board of several cosmetics. Uses only images shipped with mods
/// (or generated cover art); never touches the running game.
class PreviewPage : public Page {
    Q_OBJECT
public:
    explicit PreviewPage(AppContext& ctx, QWidget* parent = nullptr);
    void onShown() override;

private:
    void reloadList();
    void updatePreview();
    QListWidget* m_list;
    QComboBox* m_filter;
    QTabWidget* m_tabs;
    CompareSlider* m_compare;
    QLabel* m_compareNote;
    QListWidget* m_gallery;
    CompareSlider* m_galleryView;
    QWidget* m_board;
};

} // namespace d2cm
