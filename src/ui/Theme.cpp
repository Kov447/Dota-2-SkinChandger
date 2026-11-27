#include "Theme.h"

#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QPalette>
#include <QStyleFactory>

namespace d2cm::Theme {

QString styleSheet()
{
    return QStringLiteral(R"QSS(
* { outline: 0; }
QWidget { color: #e8eaf1; font-size: 10pt; }
QMainWindow, QDialog { background: #0b0d12; }
QWidget#PageRoot, QScrollArea#PageScroll, QScrollArea#PageScroll > QWidget > QWidget { background: #0b0d12; }
QToolTip { background: #1a1e29; color: #e8eaf1; border: 1px solid #262b3a; padding: 6px; border-radius: 6px; }

/* ---------- Sidebar ---------- */
QFrame#Sidebar { background: #0f1218; border-right: 1px solid #1c2029; }
QLabel#Brand { font-size: 14pt; font-weight: 700; color: #ffffff; }
QLabel#BrandSub { color: #8b93a7; font-size: 8pt; letter-spacing: 1px; }
QLabel#NavSection { color: #5f6679; font-size: 8pt; font-weight: 600; letter-spacing: 1px; padding: 10px 14px 4px 14px; }
QToolButton#NavButton {
    border: none; border-radius: 10px; padding: 9px 12px; text-align: left;
    color: #aab1c3; background: transparent; font-weight: 500;
}
QToolButton#NavButton:hover { background: #171b24; color: #ffffff; }
QToolButton#NavButton:checked {
    color: #ffffff; font-weight: 600;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 rgba(240,74,60,0.28), stop:1 rgba(240,74,60,0.04));
    border-left: 3px solid #f04a3c;
}

/* ---------- Header ---------- */
QLabel#PageTitle { font-size: 19pt; font-weight: 700; color: #ffffff; }
QLabel#PageSubtitle { color: #8b93a7; font-size: 10pt; }
QLabel#SectionTitle { font-size: 12pt; font-weight: 600; color: #ffffff; }
QLabel#Muted { color: #8b93a7; }
QLabel#Hint { color: #8b93a7; font-size: 9pt; }
QLabel#Warning { color: #f5a524; }
QLabel#Danger { color: #f43f5e; }
QLabel#Good { color: #3ecf8e; }
QLabel#TileValue { font-size: 18pt; font-weight: 700; color: #ffffff; }
QLabel#TileLabel { color: #8b93a7; font-size: 9pt; }

/* ---------- Cards ---------- */
QFrame#Card { background: #13161e; border: 1px solid #1f2430; border-radius: 14px; }
QFrame#Card:hover { border-color: #2a3040; }
QFrame#ModCard { background: #13161e; border: 1px solid #1f2430; border-radius: 14px; }
QFrame#ModCard:hover { border-color: #f04a3c; background: #161a23; }
QFrame#Banner { background: rgba(245,165,36,0.10); border: 1px solid rgba(245,165,36,0.45); border-radius: 12px; }
QFrame#SafetyBanner { background: rgba(91,156,255,0.08); border: 1px solid rgba(91,156,255,0.35); border-radius: 12px; }
QFrame#StatusBar { background: #0f1218; border-top: 1px solid #1c2029; }

/* ---------- Buttons ---------- */
QPushButton {
    background: #1a1e29; border: 1px solid #262b3a; border-radius: 9px; padding: 7px 14px; color: #e8eaf1;
}
QPushButton:hover { background: #222734; border-color: #343b4e; }
QPushButton:pressed { background: #151821; }
QPushButton:disabled { color: #5f6679; background: #14171f; border-color: #1c2029; }
QPushButton#Primary {
    border: none; color: #ffffff; font-weight: 600;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #f04a3c, stop:1 #ff7a3d);
}
QPushButton#Primary:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #ff5a4c, stop:1 #ff8a4d); }
QPushButton#Primary:disabled { background: #3a2422; color: #9a7d79; }
QPushButton#DangerButton { color: #ff8095; border-color: #4a2330; background: #1d1418; }
QPushButton#DangerButton:hover { background: #2a1820; }
QPushButton#Chip { border-radius: 14px; padding: 5px 12px; background: #151821; }
QPushButton#Chip:checked { background: rgba(240,74,60,0.22); border-color: #f04a3c; color: #ffffff; }
QToolButton { background: transparent; border: none; border-radius: 8px; padding: 4px; }
QToolButton:hover { background: #1f2430; }

/* ---------- Inputs ---------- */
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QPlainTextEdit, QTextEdit {
    background: #12151c; border: 1px solid #262b3a; border-radius: 9px; padding: 6px 10px;
    selection-background-color: #f04a3c;
}
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QPlainTextEdit:focus, QTextEdit:focus { border-color: #f04a3c; }
QComboBox::drop-down { border: none; width: 22px; }
QSpinBox::up-button, QSpinBox::down-button { width: 16px; border: none; background: transparent; }
QSpinBox::up-arrow { width: 7px; height: 7px; } QSpinBox::down-arrow { width: 7px; height: 7px; }
QComboBox QAbstractItemView { background: #13161e; border: 1px solid #262b3a; selection-background-color: #2a2f3d; }
QCheckBox { spacing: 8px; }
QCheckBox::indicator { width: 18px; height: 18px; border-radius: 5px; border: 1px solid #3a4152; background: #12151c; }
QCheckBox::indicator:checked { background: #f04a3c; border-color: #f04a3c; image: url(:/img/check.png); }
QTreeView::indicator:checked, QListView::indicator:checked { background: #f04a3c; border: 1px solid #f04a3c; border-radius: 4px; image: url(:/img/check.png); }
QTreeView::indicator:unchecked, QListView::indicator:unchecked { background: #12151c; border: 1px solid #3a4152; border-radius: 4px; }
QRadioButton::indicator { width: 16px; height: 16px; border-radius: 8px; border: 1px solid #3a4152; background: #12151c; }
QRadioButton::indicator:checked { border: 1px solid #f04a3c; background: qradialgradient(cx:0.5, cy:0.5, radius:0.5, fx:0.5, fy:0.5, stop:0 #ffffff, stop:0.38 #ffffff, stop:0.48 #f04a3c, stop:1 #f04a3c); }
QRadioButton { spacing: 8px; padding: 4px 0; }

/* ---------- Lists / tables ---------- */
QListWidget, QTreeWidget, QTableWidget, QTableView, QTreeView, QListView {
    background: #12151c; border: 1px solid #1f2430; border-radius: 12px; alternate-background-color: #151821;
}
QListWidget::item, QTreeWidget::item, QTableView::item, QTreeView::item { padding: 6px 4px; border: none; }
QListWidget::item:selected, QTreeWidget::item:selected, QTableView::item:selected, QTreeView::item:selected {
    background: rgba(240,74,60,0.22); color: #ffffff;
}
QListWidget::item:hover, QTreeWidget::item:hover, QTreeView::item:hover { background: #1a1e29; }
QHeaderView::section { background: #151821; color: #8b93a7; border: none; border-bottom: 1px solid #1f2430; padding: 7px; font-weight: 600; }
QTableCornerButton::section { background: #151821; border: none; }

/* ---------- Tabs ---------- */
QTabWidget::pane { border: none; top: -1px; }
QTabBar::tab { background: transparent; color: #8b93a7; padding: 8px 16px; border-bottom: 2px solid transparent; font-weight: 500; }
QTabBar::tab:selected { color: #ffffff; border-bottom-color: #f04a3c; }
QTabBar::tab:hover { color: #ffffff; }

/* ---------- Scrollbars ---------- */
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: #2a2f3d; border-radius: 4px; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: #3a4152; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:horizontal { background: #2a2f3d; border-radius: 4px; min-width: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }

QProgressBar { background: #12151c; border: 1px solid #262b3a; border-radius: 7px; text-align: center; height: 14px; color: #e8eaf1; }
QProgressBar::chunk { border-radius: 6px; background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #f04a3c, stop:1 #ff8a3d); }
QSplitter::handle { background: #1c2029; }
QMenu { background: #13161e; border: 1px solid #262b3a; padding: 4px; }
QMenu::item { padding: 6px 18px; border-radius: 6px; }
QMenu::item:selected { background: #222734; }
QMessageBox { background: #13161e; }
)QSS");
}

void apply(QApplication& app)
{
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette p;
    p.setColor(QPalette::Window, kBg);
    p.setColor(QPalette::WindowText, kText);
    p.setColor(QPalette::Base, kSurface);
    p.setColor(QPalette::AlternateBase, kSurface2);
    p.setColor(QPalette::Text, kText);
    p.setColor(QPalette::Button, kSurface2);
    p.setColor(QPalette::ButtonText, kText);
    p.setColor(QPalette::Highlight, kAccent);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::ToolTipBase, kSurface2);
    p.setColor(QPalette::ToolTipText, kText);
    p.setColor(QPalette::PlaceholderText, kMuted);
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x5f, 0x66, 0x79));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x5f, 0x66, 0x79));
    app.setPalette(p);

    QFont f;
#ifdef Q_OS_WIN
    f.setFamilies({QStringLiteral("Segoe UI Variable Text"), QStringLiteral("Segoe UI")});
#else
    f.setFamilies({QStringLiteral("Inter"), QStringLiteral("Noto Sans"), QStringLiteral("DejaVu Sans")});
#endif
    f.setPointSizeF(10);
    f.setHintingPreference(QFont::PreferNoHinting);
    app.setFont(f);
    app.setStyleSheet(styleSheet());
}

} // namespace d2cm::Theme
