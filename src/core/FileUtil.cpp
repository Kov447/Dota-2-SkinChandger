#include "FileUtil.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>

namespace d2cm::FileUtil {

QString sha256File(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f)) return {};
    return QString::fromLatin1(h.result().toHex());
}

QString sha256(const QByteArray& data)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

bool writeFileAtomic(const QString& path, const QByteArray& data, QString* error)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    if (f.write(data) != data.size()) {
        if (error) *error = f.errorString();
        f.cancelWriting();
        return false;
    }
    if (!f.commit()) {
        if (error) *error = f.errorString();
        return false;
    }
    return true;
}

QByteArray readFile(const QString& path, bool* ok)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (ok) *ok = false;
        return {};
    }
    if (ok) *ok = true;
    return f.readAll();
}

bool copyTree(const QString& from, const QString& to, QString* error)
{
    const QDir src(from);
    if (!src.exists()) {
        if (error) *error = QStringLiteral("Source directory does not exist: %1").arg(from);
        return false;
    }
    for (const QString& rel : listFilesRecursive(from)) {
        const QString dst = to + QLatin1Char('/') + rel;
        QDir().mkpath(QFileInfo(dst).absolutePath());
        if (QFile::exists(dst)) QFile::remove(dst);
        if (!QFile::copy(src.filePath(rel), dst)) {
            if (error) *error = QStringLiteral("Failed to copy %1").arg(rel);
            return false;
        }
    }
    return true;
}

QStringList listFilesRecursive(const QString& dir)
{
    QStringList out;
    const QDir base(dir);
    QDirIterator it(dir, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) out << base.relativeFilePath(it.next());
    out.sort();
    return out;
}

qint64 dirSize(const QString& dir)
{
    qint64 total = 0;
    QDirIterator it(dir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        total += it.fileInfo().size();
    }
    return total;
}

QString formatSize(qint64 bytes)
{
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    double v = double(bytes);
    int u = 0;
    while (v >= 1024.0 && u < 4) { v /= 1024.0; ++u; }
    return u == 0 ? QStringLiteral("%1 B").arg(bytes)
                  : QStringLiteral("%1 %2").arg(v, 0, 'f', 1).arg(QLatin1String(units[u]));
}

QString normalizeResourcePath(QString p)
{
    p.replace(QLatin1Char('\\'), QLatin1Char('/'));
    while (p.startsWith(QLatin1Char('/'))) p.remove(0, 1);
    while (p.contains(QLatin1String("//"))) p.replace(QLatin1String("//"), QLatin1String("/"));
    return p.toLower();
}

bool isInside(const QString& parent, const QString& child)
{
    QString p = QFileInfo(parent).canonicalFilePath();
    QString c = QFileInfo(child).canonicalFilePath();
    if (c.isEmpty()) c = QDir::cleanPath(QFileInfo(child).absoluteFilePath());
    if (p.isEmpty()) p = QDir::cleanPath(QFileInfo(parent).absoluteFilePath());
#ifdef Q_OS_WIN
    p = p.toLower(); c = c.toLower();
#endif
    return c == p || c.startsWith(p + QLatin1Char('/'));
}

QString sanitizeFileName(const QString& name)
{
    QString s = name;
    s.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")), QStringLiteral("_"));
    while (s.startsWith(QLatin1Char('.'))) s.remove(0, 1);
    if (s.isEmpty()) s = QStringLiteral("item");
    return s.left(96);
}

} // namespace d2cm::FileUtil
