#include "Logger.h"
#include "AppPaths.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QTextStream>
#include <cstdio>

namespace d2cm {

namespace {
QMutex g_mutex;
QFile g_file;
constexpr qint64 kMaxLogBytes = 2 * 1024 * 1024;

void handler(QtMsgType type, const QMessageLogContext&, const QString& msg)
{
    const char* level = "DEBUG";
    switch (type) {
    case QtInfoMsg: level = "INFO"; break;
    case QtWarningMsg: level = "WARN"; break;
    case QtCriticalMsg: level = "ERROR"; break;
    case QtFatalMsg: level = "FATAL"; break;
    default: break;
    }
    const QString line = QStringLiteral("%1 [%2] %3\n")
        .arg(QDateTime::currentDateTime().toString(Qt::ISODateWithMs), QString::fromLatin1(level), msg);

    QMutexLocker lock(&g_mutex);
    std::fputs(line.toLocal8Bit().constData(), stderr);
    if (g_file.isOpen()) {
        g_file.write(line.toUtf8());
        g_file.flush();
    }
}
} // namespace

QString Logger::currentLogFile() { return AppPaths::logs() + QStringLiteral("/d2cm.log"); }

void Logger::install()
{
    QDir().mkpath(AppPaths::logs());
    const QString path = currentLogFile();
    // Simple rotation: keep one previous log.
    if (QFile::exists(path) && QFileInfo(path).size() > kMaxLogBytes) {
        QFile::remove(path + QStringLiteral(".1"));
        QFile::rename(path, path + QStringLiteral(".1"));
    }
    g_file.setFileName(path);
    g_file.open(QIODevice::Append | QIODevice::Text);
    qInstallMessageHandler(handler);
}

} // namespace d2cm
