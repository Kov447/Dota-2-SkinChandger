#pragma once
#include <QString>

namespace d2cm {

/// Routes qDebug/qInfo/qWarning/qCritical into a rotating log file in
/// AppPaths::logs() (and keeps printing them to stderr).
class Logger {
public:
    static void install();
    static QString currentLogFile();
};

} // namespace d2cm
