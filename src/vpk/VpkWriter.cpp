#include "VpkWriter.h"
#include "Crc32.h"
#include "core/FileUtil.h"

#include <QCryptographicHash>
#include <QFile>
#include <QtEndian>
#include <map>

namespace d2cm {

namespace {
template <typename T>
void put(QByteArray& b, T v)
{
    char tmp[sizeof(T)];
    qToLittleEndian<T>(v, tmp);
    b.append(tmp, sizeof(T));
}
void putStr(QByteArray& b, const QString& s)
{
    b.append(s.toUtf8());
    b.append('\0');
}
} // namespace

void VpkWriter::addFile(const QString& internalPath, const QByteArray& data)
{
    m_files.insert(FileUtil::normalizeResourcePath(internalPath), data);
}

bool VpkWriter::addFileFromDisk(const QString& internalPath, const QString& diskPath, QString* error)
{
    bool ok = false;
    const QByteArray d = FileUtil::readFile(diskPath, &ok);
    if (!ok) {
        if (error) *error = QStringLiteral("Cannot read %1").arg(diskPath);
        return false;
    }
    addFile(internalPath, d);
    return true;
}

bool VpkWriter::contains(const QString& internalPath) const
{
    return m_files.contains(FileUtil::normalizeResourcePath(internalPath));
}

bool VpkWriter::write(const QString& outPath, QString* error) const
{
    if (m_files.size() > 0x7FFFFFFF) {
        if (error) *error = QStringLiteral("Too many files");
        return false;
    }
    // ext -> dir -> [(name, path)]
    std::map<QString, std::map<QString, std::map<QString, QString>>> groups;
    for (auto it = m_files.cbegin(); it != m_files.cend(); ++it) {
        const QString& p = it.key();
        const int slash = p.lastIndexOf(QLatin1Char('/'));
        const QString dir = slash < 0 ? QStringLiteral(" ") : p.left(slash);
        const QString file = slash < 0 ? p : p.mid(slash + 1);
        const int dot = file.lastIndexOf(QLatin1Char('.'));
        const QString ext = dot <= 0 ? QStringLiteral(" ") : file.mid(dot + 1);
        const QString name = dot <= 0 ? file : file.left(dot);
        groups[ext][dir][name] = p;
    }

    QByteArray tree, data;
    for (const auto& [ext, dirs] : groups) {
        putStr(tree, ext);
        for (const auto& [dir, names] : dirs) {
            putStr(tree, dir);
            for (const auto& [name, path] : names) {
                const QByteArray& content = m_files[path];
                if (qint64(data.size()) + content.size() > 0xFFFFFFFFLL) {
                    if (error) *error = QStringLiteral("Archive exceeds 4 GB single-file limit");
                    return false;
                }
                putStr(tree, name);
                put<quint32>(tree, Crc32::of(content));
                put<quint16>(tree, 0);                 // preload bytes
                put<quint16>(tree, 0x7FFF);            // stored in this file
                put<quint32>(tree, quint32(data.size()));
                put<quint32>(tree, quint32(content.size()));
                put<quint16>(tree, 0xFFFF);
                data += content;
            }
            tree.append('\0');
        }
        tree.append('\0');
    }
    tree.append('\0');

    QByteArray out;
    put<quint32>(out, 0x55AA1234u);
    put<quint32>(out, 2);
    put<quint32>(out, quint32(tree.size()));
    put<quint32>(out, quint32(data.size()));
    put<quint32>(out, 0);   // archive MD5 section size (no external chunks)
    put<quint32>(out, 48);  // other MD5 section size
    put<quint32>(out, 0);   // no signature (only Valve can sign)
    out += tree;
    out += data;
    out += QCryptographicHash::hash(tree, QCryptographicHash::Md5);
    out += QCryptographicHash::hash(QByteArray(), QCryptographicHash::Md5);
    out += QCryptographicHash::hash(out, QCryptographicHash::Md5);
    return FileUtil::writeFileAtomic(outPath, out, error);
}

} // namespace d2cm
