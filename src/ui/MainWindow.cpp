#include "MainWindow.h"
#include "AppContext.h"
#include "Icons.h"
#include "core/I18n.h"
#include "pages/BenchmarkPage.h"
#include "pages/CatalogPage.h"
#include "pages/CompatPage.h"
#include "pages/DashboardPage.h"
#include "pages/HeroesPage.h"
#include "pages/PerformancePage.h"
#include "pages/PreviewPage.h"
#include "pages/ProfilesPage.h"
#include "pages/SettingsPage.h"
#include "pages/VpkPage.h"
#include "widgets/Page.h"

#include <QButtonGroup>
#include <QCloseEvent>
#include <QComboBox>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPropertyAnimation>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace d2cm {

namespace {
struct NavEntry {
    int id;
    const char* icon;
    const char* label;
    const char* section;   // printed before the entry when non-null
};
const NavEntry kNav[] = {
    {MainWindow::Dashboard, "dashboard", "Dashboard", nullptr},
    {MainWindow::Cosmetics, "cosmetics", "Cosmetics", "CUSTOMIZE"},
    {MainWindow::Heroes, "heroes", "Heroes", nullptr},
    {MainWindow::Weather, "weather", "Weather", nullptr},
    {MainWindow::Terrain, "terrain", "Terrain", nullptr},
    {MainWindow::Preview, "preview", "Live Preview", nullptr},
    {MainWindow::Performance, "performance", "Performance", "OPTIMIZE"},
    {MainWindow::Benchmark, "benchmark", "Benchmark", nullptr},
    {MainWindow::Vpk, "vpk", "VPK Manager", "TOOLS"},
    {MainWindow::Compat, "compat", "Compatibility Checker", nullptr},
    {MainWindow::Profiles, "profiles", "Profiles", nullptr},
    {MainWindow::Settings, "settings", "Settings", nullptr},
};
} // namespace

MainWindow::MainWindow(AppContext& ctx, QWidget* parent) : QMainWindow(parent), m_ctx(ctx)
{
    setWindowTitle(QStringLiteral("D2 Cosmetic Manager"));
    setWindowIcon(Icons::icon(QStringLiteral("logo"), Qt::white, 64));
    resize(1360, 860);
    setMinimumSize(1080, 680);
    build();

    connect(&I18n::instance(), &I18n::languageChanged, this, [this] { QTimer::singleShot(0, this, &MainWindow::rebuild); });
    connect(&m_ctx, &AppContext::installChanged, this, &MainWindow::updateStatusBar);
    connect(&m_ctx, &AppContext::profileChanged, this, &MainWindow::reloadProfileCombo);
    connect(&m_ctx.updates(), &UpdateManager::gameVersionChanged, this, [this](const QString& prev, const QString& cur) {
        QMessageBox::information(this, T("Dota 2 was updated"),
                                 T("Game version changed from %1 to %2. Mods made for the previous version may show "
                                   "broken or missing visuals. Run the Compatibility Checker to review them.")
                                     .arg(prev, cur));
    });
}

void MainWindow::build()
{
    auto* root = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);
    auto* main = new QHBoxLayout();
    main->setSpacing(0);
    rootLayout->addLayout(main, 1);

    // Sidebar
    auto* side = new QFrame(root);
    side->setObjectName(QStringLiteral("Sidebar"));
    side->setFixedWidth(256);
    auto* sl = new QVBoxLayout(side);
    sl->setContentsMargins(12, 18, 12, 14);
    sl->setSpacing(2);
    auto* brandRow = new QHBoxLayout();
    brandRow->setContentsMargins(8, 0, 0, 12);
    auto* logo = new QLabel(side);
    logo->setPixmap(Icons::pixmap(QStringLiteral("logo"), Qt::white, 34));
    brandRow->addWidget(logo);
    auto* brandText = new QVBoxLayout();
    brandText->setSpacing(0);
    auto* brand = new QLabel(QStringLiteral("D2 Cosmetic"), side);
    brand->setObjectName(QStringLiteral("Brand"));
    auto* brandSub = new QLabel(T("MANAGER & FPS TOOLKIT"), side);
    brandSub->setObjectName(QStringLiteral("BrandSub"));
    brandText->addWidget(brand);
    brandText->addWidget(brandSub);
    brandRow->addLayout(brandText, 1);
    sl->addLayout(brandRow);

    m_nav = new QButtonGroup(this);
    m_nav->setExclusive(true);
    for (const NavEntry& e : kNav) {
        if (e.section) {
            auto* s = new QLabel(T(e.section), side);
            s->setObjectName(QStringLiteral("NavSection"));
            sl->addWidget(s);
        }
        auto* b = new QToolButton(side);
        b->setObjectName(QStringLiteral("NavButton"));
        b->setText(QStringLiteral("  ") + T(e.label));
        b->setIcon(Icons::navIcon(QString::fromLatin1(e.icon)));
        b->setIconSize(QSize(20, 20));
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_nav->addButton(b, e.id);
        sl->addWidget(b);
    }
    sl->addStretch();
    auto* ver = new QLabel(QStringLiteral("v%1").arg(QStringLiteral(D2CM_VERSION)), side);
    ver->setObjectName(QStringLiteral("Hint"));
    ver->setContentsMargins(10, 0, 0, 0);
    sl->addWidget(ver);
    main->addWidget(side);

    m_stack = new QStackedWidget(root);
    main->addWidget(m_stack, 1);
    m_pages = QVector<QWidget*>(PageCount, nullptr);
    for (int i = 0; i < PageCount; ++i) {
        auto* holder = new QWidget(m_stack);   // replaced lazily by the real page
        m_stack->addWidget(holder);
    }
    connect(m_nav, &QButtonGroup::idClicked, this, &MainWindow::navigate);

    // Status bar
    auto* status = new QFrame(root);
    status->setObjectName(QStringLiteral("StatusBar"));
    auto* stl = new QHBoxLayout(status);
    stl->setContentsMargins(16, 6, 16, 6);
    m_gameStatus = new QLabel(status);
    m_gameStatus->setObjectName(QStringLiteral("Hint"));
    stl->addWidget(m_gameStatus, 1);
    auto* pl = new QLabel(T("Active profile:"), status);
    pl->setObjectName(QStringLiteral("Hint"));
    stl->addWidget(pl);
    m_profileCombo = new QComboBox(status);
    m_profileCombo->setMinimumWidth(180);
    connect(m_profileCombo, &QComboBox::currentIndexChanged, this, [this](int) {
        if (m_updatingCombo) return;
        m_ctx.profiles().setActive(m_profileCombo->currentData().toInt());
    });
    stl->addWidget(m_profileCombo);
    rootLayout->addWidget(status);

    setCentralWidget(root);
    reloadProfileCombo();
    updateStatusBar();
    navigate(m_current);
}

QWidget* MainWindow::createPage(int id)
{
    Page* p = nullptr;
    switch (id) {
    case Dashboard: p = new DashboardPage(m_ctx); break;
    case Cosmetics: p = new CatalogPage(m_ctx, CatalogPage::Mode::All); break;
    case Heroes: p = new HeroesPage(m_ctx); break;
    case Weather: p = new CatalogPage(m_ctx, CatalogPage::Mode::Weather); break;
    case Terrain: p = new CatalogPage(m_ctx, CatalogPage::Mode::Terrain); break;
    case Preview: p = new PreviewPage(m_ctx); break;
    case Performance: p = new PerformancePage(m_ctx); break;
    case Benchmark: p = new BenchmarkPage(m_ctx); break;
    case Vpk: p = new VpkPage(m_ctx); break;
    case Compat: p = new CompatPage(m_ctx); break;
    case Profiles: p = new ProfilesPage(m_ctx); break;
    case Settings: p = new SettingsPage(m_ctx); break;
    default: return nullptr;
    }
    connect(p, &Page::navigateTo, this, &MainWindow::navigate);
    return p;
}

void MainWindow::navigate(int page)
{
    if (page < 0 || page >= PageCount) return;
    if (!m_pages[page]) {
        QWidget* real = createPage(page);
        QWidget* old = m_stack->widget(page);
        m_stack->insertWidget(page, real);
        m_stack->removeWidget(old);
        old->deleteLater();
        m_pages[page] = real;
    }
    m_current = page;
    if (auto* b = m_nav->button(page)) b->setChecked(true);
    QWidget* w = m_pages[page];
    m_stack->setCurrentIndex(page);
    if (auto* p = qobject_cast<Page*>(w)) p->onShown();

    if (m_ctx.settings().boolean(SettingsStore::kAnimations, true)) {
        auto* eff = new QGraphicsOpacityEffect(w);
        w->setGraphicsEffect(eff);
        auto* a = new QPropertyAnimation(eff, "opacity", w);
        a->setDuration(180);
        a->setStartValue(0.0);
        a->setEndValue(1.0);
        a->setEasingCurve(QEasingCurve::OutCubic);
        connect(a, &QPropertyAnimation::finished, w, [w] { w->setGraphicsEffect(nullptr); });
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

void MainWindow::rebuild()
{
    const int cur = m_current;
    QWidget* old = takeCentralWidget();
    if (old) old->deleteLater();
    m_pages.clear();
    m_current = cur;
    build();
}

void MainWindow::updateStatusBar()
{
    const DotaInstall& i = m_ctx.install();
    QString txt;
    if (i.found)
        txt = QStringLiteral("<span style='color:#3ecf8e'>●</span> ") +
              T("Dota 2 detected · version %1").arg(i.versionKey().isEmpty() ? T("unknown") : i.versionKey());
    else
        txt = QStringLiteral("<span style='color:#f5a524'>●</span> ") + T("Dota 2 not detected");
    m_gameStatus->setText(txt);
}

void MainWindow::reloadProfileCombo()
{
    m_updatingCombo = true;
    m_profileCombo->clear();
    const int active = m_ctx.activeProfileId();
    for (const Profile& p : m_ctx.profiles().list()) {
        m_profileCombo->addItem(p.name, p.id);
        if (p.id == active) m_profileCombo->setCurrentIndex(m_profileCombo->count() - 1);
    }
    m_updatingCombo = false;
}

void MainWindow::closeEvent(QCloseEvent* e)
{
    if (m_ctx.benchmark().isCapturing()) {
        if (QMessageBox::question(this, T("Capture running"), T("A benchmark capture is running. Stop it and quit?")) !=
            QMessageBox::Yes) {
            e->ignore();
            return;
        }
        m_ctx.benchmark().cancelCapture();
    }
    e->accept();
}

} // namespace d2cm
