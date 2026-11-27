#include "VpkPage.h"
#include "core/AppPaths.h"
#include "core/FileUtil.h"
#include "core/I18n.h"
#include "ui/AppContext.h"
#include "ui/Icons.h"
#include "ui/widgets/Card.h"
#include "vpk/VpkArchive.h"
#include "vpk/VpkWriter.h"

#include <QAbstractTableModel>
#include <QComboBox>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QTableView>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QtConcurrent>

namespace d2cm {

/// Flat table model over the entries of an open archive.
class VpkEntryModel : public QAbstractTableModel {
public:
    using QAbstractTableModel::QAbstractTableModel;
    void setArchive(std::shared_ptr<VpkArchive> a)
    {
        beginResetModel();
        m_a = std::move(a);
        endResetModel();
    }
    int rowCount(const QModelIndex& p = {}) const override { return (p.isValid() || !m_a) ? 0 : int(m_a->entries().size()); }
    int columnCount(const QModelIndex& = {}) const override { return 4; }
    QVariant data(const QModelIndex& i, int role) const override
    {
        if (!m_a || !i.isValid()) return {};
        const VpkEntry& e = m_a->entries()[i.row()];
        if (role == Qt::DisplayRole) {
            switch (i.column()) {
            case 0: return e.path;
            case 1: return FileUtil::formatSize(e.totalSize());
            case 2: return e.inDirFile() ? QStringLiteral("dir") : QStringLiteral("%1").arg(e.archiveIndex, 3, 10, QLatin1Char('0'));
            case 3: return QStringLiteral("%1").arg(e.crc, 8, 16, QLatin1Char('0'));
            }
        }
        if (role == Qt::UserRole) return i.column() == 1 ? QVariant(e.totalSize()) : data(i, Qt::DisplayRole);
        return {};
    }
    QVariant headerData(int s, Qt::Orientation o, int role) const override
    {
        if (o != Qt::Horizontal || role != Qt::DisplayRole) return {};
        switch (s) {
        case 0: return T("Path");
        case 1: return T("Size");
        case 2: return T("Chunk");
        case 3: return QStringLiteral("CRC32");
        }
        return {};
    }

private:
    std::shared_ptr<VpkArchive> m_a;
};

VpkPage::VpkPage(AppContext& ctx, QWidget* parent) : Page(ctx, parent)
{
    QVBoxLayout* l = Ui::scaffold(this, T("VPK Manager"),
                                  T("Inspect VPK archives read-only, extract files, verify integrity and build archives from folders."), false);
    auto* bar = new QHBoxLayout();
    auto* open = Ui::primary(T("Open VPK…"), this);
    connect(open, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, T("Open VPK archive"), QString(), T("VPK archives (*.vpk)"));
        if (!f.isEmpty()) openArchive(f);
    });
    bar->addWidget(open);
    auto* game = new QPushButton(T("Open game archive (pak01)"), this);
    game->setToolTip(T("Opens the game's own pak01_dir.vpk read-only."));
    connect(game, &QPushButton::clicked, this, [this] {
        if (!m_ctx.install().found) {
            QMessageBox::information(this, T("Dota 2 not found"), T("Set the game folder in Settings first."));
            return;
        }
        openArchive(m_ctx.install().pakPath);
    });
    bar->addWidget(game);
    auto* lib = new QComboBox(this);
    lib->addItem(T("Open a library mod…"), QString());
    for (const auto& m : m_ctx.library().list())
        if (!m.manifest.vpk.isEmpty()) lib->addItem(m.manifest.name, m.vpkPath());
    connect(lib, &QComboBox::activated, this, [this, lib](int i) {
        if (i > 0) openArchive(lib->itemData(i).toString());
        lib->setCurrentIndex(0);
    });
    bar->addWidget(lib);
    bar->addStretch();
    auto* build = new QPushButton(T("Build VPK from folder…"), this);
    connect(build, &QPushButton::clicked, this, &VpkPage::buildFromFolder);
    bar->addWidget(build);
    l->addLayout(bar);

    auto* infoCard = new Card(QString(), this);
    m_info = Ui::muted(T("No archive open."), infoCard);
    m_info->setTextInteractionFlags(Qt::TextSelectableByMouse);
    infoCard->body()->addWidget(m_info);
    l->addWidget(infoCard);

    auto* fr = new QHBoxLayout();
    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(T("Filter paths (e.g. models/heroes/axe)…"));
    m_filter->addAction(Icons::icon(QStringLiteral("search")), QLineEdit::LeadingPosition);
    m_filter->setClearButtonEnabled(true);
    fr->addWidget(m_filter, 1);
    m_ext = new QComboBox(this);
    m_ext->addItem(T("All types"), QString());
    fr->addWidget(m_ext);
    auto* extract = new QPushButton(T("Extract selected…"), this);
    connect(extract, &QPushButton::clicked, this, &VpkPage::extractSelected);
    fr->addWidget(extract);
    m_verifyBtn = new QPushButton(T("Verify integrity"), this);
    connect(m_verifyBtn, &QPushButton::clicked, this, &VpkPage::verify);
    fr->addWidget(m_verifyBtn);
    l->addLayout(fr);

    m_model = new VpkEntryModel(this);
    m_proxy = new QSortFilterProxyModel(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->setSortRole(Qt::UserRole);
    m_proxy->setFilterKeyColumn(0);
    m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_view = new QTableView(this);
    m_view->setModel(m_proxy);
    m_view->setSortingEnabled(true);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setAlternatingRowColors(true);
    m_view->verticalHeader()->hide();
    m_view->verticalHeader()->setDefaultSectionSize(26);
    m_view->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_view->setWordWrap(false);
    l->addWidget(m_view, 1);

    auto* foot = new QHBoxLayout();
    m_result = Ui::hint(T("Extracted Valve assets are for personal inspection only; do not redistribute them."), this);
    foot->addWidget(m_result, 1);
    m_progress = new QProgressBar(this);
    m_progress->setFixedWidth(260);
    m_progress->hide();
    foot->addWidget(m_progress);
    l->addLayout(foot);

    auto* debounce = new QTimer(this);
    debounce->setSingleShot(true);
    debounce->setInterval(200);
    connect(debounce, &QTimer::timeout, this, &VpkPage::applyFilter);
    connect(m_filter, &QLineEdit::textChanged, debounce, qOverload<>(&QTimer::start));
    connect(m_ext, &QComboBox::currentIndexChanged, this, &VpkPage::applyFilter);
}

VpkPage::~VpkPage()
{
    if (m_cancel) m_cancel->store(true);
}

void VpkPage::applyFilter()
{
    const QString t = QRegularExpression::escape(m_filter->text().trimmed());
    const QString ext = m_ext->currentData().toString();
    QString pattern = t.isEmpty() ? QStringLiteral(".*") : QStringLiteral(".*%1.*").arg(t);
    if (!ext.isEmpty()) pattern += QStringLiteral("\\.%1$").arg(QRegularExpression::escape(ext));
    m_proxy->setFilterRegularExpression(QRegularExpression(pattern, QRegularExpression::CaseInsensitiveOption));
}

void VpkPage::openArchive(const QString& path)
{
    auto a = std::make_shared<VpkArchive>();
    QString err;
    if (!a->open(path, &err)) {
        QMessageBox::warning(this, T("Cannot open archive"), err);
        return;
    }
    m_vpk = a;
    m_model->setArchive(a);
    m_ext->blockSignals(true);
    m_ext->clear();
    m_ext->addItem(T("All types"), QString());
    for (const QString& e : a->extensions())
        if (!e.isEmpty()) m_ext->addItem(e, e);
    m_ext->blockSignals(false);
    applyFilter();
    const QStringList missing = a->missingArchives();
    QString info = QStringLiteral("<b>%1</b><br>").arg(path.toHtmlEscaped());
    info += T("VPK v%1 · %2 files · %3 data · %4 chunk archive(s) · %5")
                .arg(a->version()).arg(a->entries().size()).arg(FileUtil::formatSize(a->totalDataSize()))
                .arg(a->archiveCount())
                .arg(a->hasSignature() ? T("signed (signature present, not verified)") : T("unsigned"));
    if (!missing.isEmpty())
        info += QStringLiteral("<br><span style='color:#f43f5e'>") + T("Missing chunks: %1").arg(missing.join(QStringLiteral(", "))) +
                QStringLiteral("</span>");
    m_info->setText(info);
    m_result->setText(T("Archive opened read-only."));
}

void VpkPage::extractSelected()
{
    if (!m_vpk) return;
    QModelIndexList rows = m_view->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        QMessageBox::information(this, T("Nothing selected"), T("Select one or more files in the list."));
        return;
    }
    const QString dir = QFileDialog::getExistingDirectory(this, T("Extract to folder"), AppPaths::exports());
    if (dir.isEmpty()) return;
    if (m_ctx.install().found && FileUtil::isInside(m_ctx.install().installDir, dir)) {
        QMessageBox::warning(this, T("Not allowed"), T("Extracting into the Dota 2 folder is disabled. Choose another folder."));
        return;
    }
    int ok = 0;
    QStringList errors;
    for (const QModelIndex& r : rows) {
        const VpkEntry& e = m_vpk->entries()[m_proxy->mapToSource(r).row()];
        QString err;
        if (m_vpk->extract(e, dir, &err)) ++ok;
        else errors << err;
    }
    m_result->setText(T("Extracted %1 of %2 files.").arg(ok).arg(rows.size()));
    if (!errors.isEmpty()) QMessageBox::warning(this, T("Some files failed"), errors.mid(0, 20).join(QLatin1Char('\n')));
    else QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void VpkPage::verify()
{
    if (!m_vpk) return;
    if (m_cancel) {   // running: cancel
        m_cancel->store(true);
        return;
    }
    m_cancel = std::make_shared<std::atomic_bool>(false);
    m_progress->setRange(0, int(m_vpk->entries().size()));
    m_progress->setValue(0);
    m_progress->show();
    m_verifyBtn->setText(T("Cancel verification"));
    // Open a separate reader for the worker thread (file handles are not shared).
    const QString path = m_vpk->path();
    auto cancel = m_cancel;
    QPointer<VpkPage> self(this);
    auto* w = new QFutureWatcher<VpkVerifyReport>(this);
    connect(w, &QFutureWatcher<VpkVerifyReport>::finished, this, [this, w] {
        const VpkVerifyReport r = w->result();
        w->deleteLater();
        m_cancel.reset();
        m_progress->hide();
        m_verifyBtn->setText(T("Verify integrity"));
        if (r.cancelled) {
            m_result->setText(T("Verification cancelled."));
            return;
        }
        QString msg = T("%1 files checked, %2 CRC failures, %3 read errors.").arg(r.checked).arg(r.crcFailures).arg(r.readFailures);
        if (r.treeMd5Present)
            msg += QStringLiteral(" ") + T("Directory checksum: %1. Whole-file checksum: %2.")
                                             .arg(r.treeMd5Ok ? T("OK") : T("FAILED"), r.wholeFileMd5Ok ? T("OK") : T("FAILED"));
        if (r.archiveChunksChecked)
            msg += QStringLiteral(" ") + T("Chunk checksums: %1/%2 OK.").arg(r.archiveChunksChecked - r.archiveChunkFailures).arg(r.archiveChunksChecked);
        m_result->setText((r.ok() ? QStringLiteral("✔ ") : QStringLiteral("✖ ")) + msg);
        if (!r.failedPaths.isEmpty())
            QMessageBox::warning(this, T("Integrity problems"), r.failedPaths.mid(0, 30).join(QLatin1Char('\n')) +
                                 (m_vpk && m_vpk->path() == m_ctx.install().pakPath
                                      ? QStringLiteral("\n\n") + T("For game files use Steam → Dota 2 → Properties → Installed Files → Verify integrity.")
                                      : QString()));
    });
    w->setFuture(QtConcurrent::run([path, cancel, self] {
        VpkArchive local;
        VpkVerifyReport r;
        if (!local.open(path)) { r.readFailures = 1; return r; }
        return local.verify([self](int done, int) {
            QMetaObject::invokeMethod(qApp, [self, done] { if (self) self->m_progress->setValue(done); }, Qt::QueuedConnection);
        }, cancel.get());
    }));
}

void VpkPage::buildFromFolder()
{
    const QString dir = QFileDialog::getExistingDirectory(this, T("Folder to pack (its contents become the archive root)"));
    if (dir.isEmpty()) return;
    const QString out = QFileDialog::getSaveFileName(this, T("Save VPK"), AppPaths::exports() + QStringLiteral("/pak01_dir.vpk"),
                                                     T("VPK archives (*.vpk)"));
    if (out.isEmpty()) return;
    if (m_ctx.install().found && FileUtil::isInside(m_ctx.install().installDir, QFileInfo(out).absolutePath())) {
        QMessageBox::warning(this, T("Not allowed"), T("Saving into the Dota 2 folder is disabled. Choose another folder."));
        return;
    }
    VpkWriter w;
    QString err;
    for (const QString& rel : FileUtil::listFilesRecursive(dir))
        if (!w.addFileFromDisk(rel, dir + QLatin1Char('/') + rel, &err)) {
            QMessageBox::warning(this, T("Build failed"), err);
            return;
        }
    if (w.fileCount() == 0) {
        QMessageBox::information(this, T("Empty folder"), T("The folder contains no files."));
        return;
    }
    if (!w.write(out, &err)) {
        QMessageBox::warning(this, T("Build failed"), err);
        return;
    }
    openArchive(out);
    m_result->setText(T("Built %1 with %2 files.").arg(QFileInfo(out).fileName()).arg(w.fileCount()));
}

} // namespace d2cm
