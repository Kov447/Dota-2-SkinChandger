#include "ModPackager.h"
#include "core/FileUtil.h"
#include "vpk/VpkWriter.h"

#include <QFileInfo>
#include <QHash>

namespace d2cm {

PackResult ModPackager::pack(const QVector<ModRecord>& ordered, const QString& outputPath) const
{
    PackResult r;
    r.outputPath = outputPath;
    if (ordered.isEmpty()) {
        r.error = QStringLiteral("No mods selected");
        return r;
    }
    VpkWriter w;
    QHash<QString, int> owner;           // path -> index in overrides or -1
    QHash<QString, QString> winnerOf;
    for (const ModRecord& rec : ordered) {
        for (const ModFile& f : m_lib.files(rec.id(), rec.manifest.version)) {
            if (winnerOf.contains(f.path)) {
                int idx = owner.value(f.path, -1);
                if (idx < 0) {
                    r.overrides.push_back({f.path, winnerOf.value(f.path), {}});
                    idx = int(r.overrides.size()) - 1;
                    owner.insert(f.path, idx);
                }
                r.overrides[idx].losers << rec.id();
                continue;
            }
            QString err;
            const QByteArray d = m_lib.readFile(rec, f.path, &err);
            if (!err.isEmpty()) {
                r.error = QStringLiteral("%1: %2").arg(rec.id(), err);
                return r;
            }
            w.addFile(f.path, d);
            winnerOf.insert(f.path, rec.id());
            r.bytes += d.size();
        }
    }
    r.fileCount = w.fileCount();
    if (!w.write(outputPath, &r.error)) return r;
    r.ok = true;
    return r;
}

} // namespace d2cm
