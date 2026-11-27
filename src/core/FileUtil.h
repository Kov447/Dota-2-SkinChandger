#pragma once
#include <QByteArray>
#include <QString>
#include <QStringList>

namespace d2cm::FileUtil {

/// Hex SHA-256 of a file, empty string on error.
QString sha256File(const QString& path);
QString sha256(const QByteArray& data);

/// Atomically replaces @p path with @p data (QSaveFile).
bool writeFileAtomic(const QString& path, const QByteArray& data, QString* error = nullptr);
QByteArray readFile(const QString& path, bool* ok = nullptr);

/// Recursively copies a directory tree. Existing files are overwritten.
bool copyTree(const QString& from, const QString& to, QString* error = nullptr);

/// Lists all regular files under @p dir as '/'-separated paths relative to it.
QStringList listFilesRecursive(const QString& dir);

/// Total size of all files under a directory.
qint64 dirSize(const QString& dir);

/// Human readable size: "1.4 MB".
QString formatSize(qint64 bytes);

/// Normalises an archive path: lowercase, forward slashes, no leading slash.
QString normalizeResourcePath(QString p);

/// True if @p child is inside @p parent (after canonicalisation).
bool isInside(const QString& parent, const QString& child);

/// Safe filename component (strips path separators and odd chars).
QString sanitizeFileName(const QString& name);

} // namespace d2cm::FileUtil
