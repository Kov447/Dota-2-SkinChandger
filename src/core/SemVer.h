#pragma once
#include <QString>

namespace d2cm {

/// Minimal semantic version (MAJOR.MINOR.PATCH[-pre]) with ordering.
/// Missing components default to 0, so "7.37" == "7.37.0".
struct SemVer {
    int major = 0, minor = 0, patch = 0;
    QString pre;
    bool valid = false;

    static SemVer parse(const QString& s);
    QString toString() const;
    int compare(const SemVer& o) const;
    bool operator<(const SemVer& o) const { return compare(o) < 0; }
    bool operator==(const SemVer& o) const { return compare(o) == 0; }
};

} // namespace d2cm
