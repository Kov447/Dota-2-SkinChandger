#include "VpkArchive.h"
#include "Crc32.h"
#include "core/FileUtil.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QtEndian>
#include <algorithm>

namespace d2cm {

namespace {
constexpr quint32 kSignature = 0x55AA1234u;
constexpr quint16 kTerminator = 0xFFFFu;
constexpr quint16 kDirIndex = 0x7FFFu;
constexpr int kMaxFailedPaths = 200;

struct Cursor {
    const QByteArray& b;
    qsizetype pos = 0;
    bool ok = true;

    template <typename T>
    T read()
    {
        if (pos + qsizetype(sizeof(T)) > b.size()) { ok = false; return T{}; }
        T v = qFromLittleEndian<T>(b.constData() + pos);
        pos += sizeof(T);
        return v;
    }
    QString cstr()
    {
        const qsizetype end = b.indexOf('\0', pos);
        if (end < 0) { ok = false; return {}; }
        QString s = QString::fromUtf8(b.constData() + pos, end - pos);
        pos = end + 1;
        return s;
    }
};
} // namespace

VpkArchive::VpkArchive() = default;
VpkArchive::~VpkArchive() { close(); }

void VpkArchive::close()
{
    m_chunks.clear();
    m_entries.clear();
    m_index.clear();
    m_open = false;
    m_version = m_treeSize = m_fileDataSize = m_archiveMd5Size = m_otherMd5Size = m_signatureSize = 0;
    m_archiveCount = 0;
    m_totalData = 0;
}

bool VpkArchive::open(const QString& path, QString* error)
{
    close();
    m_path = QFileInfo(path).absoluteFilePath();
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open %1: %2").arg(path, f.errorString());
        return false;
    }
    const QByteArray head = f.read(28);
    Cursor c{head};
    const quint32 sig = c.read<quint32>();
    m_version = c.read<quint32>();
    m_treeSize = c.read<quint32>();
    if (!c.ok || sig != kSignature) {
        if (error) *error = QStringLiteral("Not a VPK file (bad signature)");
        return false;
    }
    if (m_version != 1 && m_version != 2) {
        if (error) *error = QStringLiteral("Unsupported VPK version %1").arg(m_version);
        return false;
    }
    if (m_version == 2) {
        m_fileDataSize = c.read<quint32>();
        m_archiveMd5Size = c.read<quint32>();
        m_otherMd5Size = c.read<quint32>();
        m_signatureSize = c.read<quint32>();
        if (!c.ok) {
            if (error) *error = QStringLiteral("Truncated VPK header");
            return false;
        }
    }
    if (qint64(headerSize()) + m_treeSize > f.size()) {
        if (error) *error = QStringLiteral("Directory tree exceeds file size (corrupt archive)");
        return false;
    }
    f.seek(headerSize());
    const QByteArray tree = f.read(m_treeSize);

    const QString fileName = QFileInfo(m_path).fileName();
    m_isDirFile = fileName.endsWith(QLatin1String("_dir.vpk"), Qt::CaseInsensitive);
    m_baseName = m_isDirFile ? m_path.left(m_path.size() - int(qstrlen("_dir.vpk"))) : m_path;

    if (!parseTree(tree, error)) {
        close();
        return false;
    }
    m_open = true;
    return true;
}

bool VpkArchive::parseTree(const QByteArray& tree, QString* error)
{
    Cursor c{tree};
    const qint64 treeStart = headerSize();
    int maxArchive = -1;
    for (;;) {
        const QString ext = c.cstr();
        if (!c.ok) break;
        if (ext.isEmpty()) break;
        for (;;) {
            const QString dir = c.cstr();
            if (!c.ok || dir.isEmpty()) break;
            for (;;) {
                const QString name = c.cstr();
                if (!c.ok || name.isEmpty()) break;
                VpkEntry e;
                e.crc = c.read<quint32>();
                e.preloadSize = c.read<quint16>();
                e.archiveIndex = c.read<quint16>();
                e.offset = c.read<quint32>();
                e.length = c.read<quint32>();
                const quint16 term = c.read<quint16>();
                if (!c.ok || term != kTerminator) {
                    if (error) *error = QStringLiteral("Corrupt directory entry near tree offset %1").arg(c.pos);
                    return false;
                }
                e.preloadOffset = treeStart + c.pos;
                c.pos += e.preloadSize;
                if (c.pos > tree.size()) {
                    if (error) *error = QStringLiteral("Preload data exceeds tree size");
                    return false;
                }
                QString full;
                if (dir != QLatin1String(" ")) full = dir + QLatin1Char('/');
                full += name;
                if (ext != QLatin1String(" ")) full += QLatin1Char('.') + ext;
                e.path = FileUtil::normalizeResourcePath(full);
                if (!e.inDirFile()) maxArchive = std::max(maxArchive, int(e.archiveIndex));
                m_totalData += e.totalSize();
                m_index.insert(e.path, int(m_entries.size()));
                m_entries.push_back(std::move(e));
            }
            if (!c.ok) break;
        }
        if (!c.ok) break;
    }
    if (!c.ok) {
        if (error) *error = QStringLiteral("Directory tree is truncated");
        return false;
    }
    m_archiveCount = maxArchive + 1;
    return true;
}

QString VpkArchive::archivePath(int index) const
{
    if (index == kDirIndex || !m_isDirFile) return m_path;
    return QStringLiteral("%1_%2.vpk").arg(m_baseName).arg(index, 3, 10, QLatin1Char('0'));
}

QStringList VpkArchive::missingArchives() const
{
    QStringList out;
    for (int i = 0; i < m_archiveCount; ++i)
        if (!QFile::exists(archivePath(i))) out << QFileInfo(archivePath(i)).fileName();
    return out;
}

const VpkEntry* VpkArchive::find(const QString& path) const
{
    const auto it = m_index.constFind(FileUtil::normalizeResourcePath(path));
    return it == m_index.constEnd() ? nullptr : &m_entries[*it];
}

QStringList VpkArchive::extensions() const
{
    QSet<QString> s;
    for (const auto& e : m_entries) {
        const int dot = e.path.lastIndexOf(QLatin1Char('.'));
        const int slash = e.path.lastIndexOf(QLatin1Char('/'));
        s.insert(dot > slash ? e.path.mid(dot + 1) : QString());
    }
    QStringList l(s.begin(), s.end());
    l.sort();
    return l;
}

QFile* VpkArchive::chunk(int index) const
{
    auto it = m_chunks.find(index);
    if (it != m_chunks.end()) return it->get();
    auto f = std::make_shared<QFile>(archivePath(index));
    if (!f->open(QIODevice::ReadOnly)) return nullptr;
    // Keep a bounded number of handles open.
    if (m_chunks.size() > 16) m_chunks.clear();
    m_chunks.insert(index, f);
    return f.get();
}

QByteArray VpkArchive::read(const VpkEntry& e, QString* error) const
{
    QByteArray out;
    out.reserve(qsizetype(e.totalSize()));
    QFile* dir = chunk(kDirIndex);
    if (!dir) {
        if (error) *error = QStringLiteral("Cannot open %1").arg(m_path);
        return {};
    }
    if (e.preloadSize) {
        dir->seek(e.preloadOffset);
        out += dir->read(e.preloadSize);
    }
    if (e.length) {
        QFile* src = nullptr;
        qint64 off = e.offset;
        if (e.inDirFile()) {
            src = dir;
            off += qint64(headerSize()) + m_treeSize;
        } else {
            src = chunk(e.archiveIndex);
        }
        if (!src) {
            if (error) *error = QStringLiteral("Missing archive chunk %1").arg(QFileInfo(archivePath(e.archiveIndex)).fileName());
            return {};
        }
        if (!src->seek(off)) {
            if (error) *error = QStringLiteral("Seek failed in %1").arg(src->fileName());
            return {};
        }
        out += src->read(e.length);
    }
    if (out.size() != e.totalSize()) {
        if (error) *error = QStringLiteral("Short read for %1").arg(e.path);
        return {};
    }
    return out;
}

bool VpkArchive::extract(const VpkEntry& e, const QString& destDir, QString* error) const
{
    const QString target = QDir::cleanPath(destDir + QLatin1Char('/') + e.path);
    const QString root = QDir::cleanPath(QFileInfo(destDir).absoluteFilePath());
    if (!QFileInfo(target).absoluteFilePath().startsWith(root + QLatin1Char('/'))) {
        if (error) *error = QStringLiteral("Refusing to extract outside destination: %1").arg(e.path);
        return false;
    }
    const QByteArray data = read(e, error);
    if (data.isNull() && e.totalSize() > 0) return false;
    if (Crc32::of(data) != e.crc) {
        if (error) *error = QStringLiteral("CRC mismatch for %1").arg(e.path);
        return false;
    }
    return FileUtil::writeFileAtomic(target, data, error);
}

VpkVerifyReport VpkArchive::verify(const Progress& progress, const std::atomic_bool* cancel) const
{
    VpkVerifyReport r;
    // Sort by (archive, offset) for sequential disk access.
    QVector<int> order(m_entries.size());
    for (int i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [this](int a, int b) {
        const auto& x = m_entries[a];
        const auto& y = m_entries[b];
        return x.archiveIndex != y.archiveIndex ? x.archiveIndex < y.archiveIndex : x.offset < y.offset;
    });
    const int total = int(order.size());
    for (int k = 0; k < total; ++k) {
        if (cancel && cancel->load()) { r.cancelled = true; return r; }
        const VpkEntry& e = m_entries[order[k]];
        QString err;
        const QByteArray d = read(e, &err);
        ++r.checked;
        if (!err.isEmpty()) {
            ++r.readFailures;
            if (r.failedPaths.size() < kMaxFailedPaths) r.failedPaths << e.path + QStringLiteral(" (") + err + QLatin1Char(')');
        } else if (Crc32::of(d) != e.crc) {
            ++r.crcFailures;
            if (r.failedPaths.size() < kMaxFailedPaths) r.failedPaths << e.path + QStringLiteral(" (CRC)");
        }
        if (progress && (k % 256 == 0 || k + 1 == total)) progress(k + 1, total);
    }

    // VPK v2 MD5 sections.
    if (m_version == 2 && m_otherMd5Size >= 48) {
        QFile f(m_path);
        if (f.open(QIODevice::ReadOnly)) {
            const qint64 treeStart = headerSize();
            f.seek(treeStart);
            const QByteArray tree = f.read(m_treeSize);
            const qint64 archiveMd5Start = treeStart + m_treeSize + m_fileDataSize;
            f.seek(archiveMd5Start);
            const QByteArray archiveMd5 = f.read(m_archiveMd5Size);
            const QByteArray other = f.read(48);
            r.treeMd5Present = other.size() == 48;
            if (r.treeMd5Present) {
                r.treeMd5Ok = QCryptographicHash::hash(tree, QCryptographicHash::Md5) == other.mid(0, 16);
                // Whole-file checksum covers everything before it.
                f.seek(0);
                QCryptographicHash h(QCryptographicHash::Md5);
                qint64 remaining = archiveMd5Start + m_archiveMd5Size + 32;
                while (remaining > 0) {
                    const QByteArray chunkData = f.read(std::min<qint64>(remaining, 1 << 20));
                    if (chunkData.isEmpty()) break;
                    h.addData(chunkData);
                    remaining -= chunkData.size();
                }
                r.wholeFileMd5Ok = h.result() == other.mid(32, 16);
            }
            // Per-chunk MD5 entries: (archiveIndex, offset, count, md5[16]).
            for (qsizetype p = 0; p + 28 <= archiveMd5.size(); p += 28) {
                if (cancel && cancel->load()) { r.cancelled = true; return r; }
                const quint32 idx = qFromLittleEndian<quint32>(archiveMd5.constData() + p);
                const quint32 off = qFromLittleEndian<quint32>(archiveMd5.constData() + p + 4);
                const quint32 cnt = qFromLittleEndian<quint32>(archiveMd5.constData() + p + 8);
                const QByteArray md5 = archiveMd5.mid(p + 12, 16);
                QFile* src = chunk(int(idx));
                ++r.archiveChunksChecked;
                if (!src) { ++r.archiveChunkFailures; continue; }
                qint64 base = 0;
                if (idx == kDirIndex) base = qint64(headerSize()) + m_treeSize;
                src->seek(base + off);
                const QByteArray block = src->read(cnt);
                if (QCryptographicHash::hash(block, QCryptographicHash::Md5) != md5) ++r.archiveChunkFailures;
            }
        }
    }
    return r;
}

} // namespace d2cm
