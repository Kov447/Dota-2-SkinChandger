#include "SemVer.h"

#include <QRegularExpression>

namespace d2cm {

SemVer SemVer::parse(const QString& s)
{
    static const QRegularExpression re(
        QStringLiteral(R"(^\s*v?(\d+)(?:\.(\d+))?(?:\.(\d+))?(?:-([0-9A-Za-z.-]+))?\s*$)"));
    SemVer v;
    const auto m = re.match(s);
    if (!m.hasMatch()) return v;
    v.major = m.captured(1).toInt();
    v.minor = m.captured(2).isEmpty() ? 0 : m.captured(2).toInt();
    v.patch = m.captured(3).isEmpty() ? 0 : m.captured(3).toInt();
    v.pre = m.captured(4);
    v.valid = true;
    return v;
}

QString SemVer::toString() const
{
    QString s = QStringLiteral("%1.%2.%3").arg(major).arg(minor).arg(patch);
    if (!pre.isEmpty()) s += QLatin1Char('-') + pre;
    return s;
}

int SemVer::compare(const SemVer& o) const
{
    if (major != o.major) return major < o.major ? -1 : 1;
    if (minor != o.minor) return minor < o.minor ? -1 : 1;
    if (patch != o.patch) return patch < o.patch ? -1 : 1;
    // A pre-release sorts before the release.
    if (pre == o.pre) return 0;
    if (pre.isEmpty()) return 1;
    if (o.pre.isEmpty()) return -1;
    return pre < o.pre ? -1 : 1;
}

} // namespace d2cm
