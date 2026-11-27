#pragma once
#include <QList>
#include <QString>
#include <memory>

namespace d2cm {

/// Valve KeyValues (KV1 / VDF) tree. Used to read Steam's
/// libraryfolders.vdf / appmanifest_570.acf, Dota's video.txt and the
/// hero list in scripts/npc/npc_heroes.txt. Children preserve file order
/// and may contain duplicate keys, exactly as in the source format.
class KeyValues {
public:
    QString key;
    QString value;                       ///< leaf value (empty for sections)
    QList<std::shared_ptr<KeyValues>> children;
    bool isSection = false;

    /// Parses text. Returns a synthetic root section whose children are the
    /// top-level entries. On error returns nullptr and fills @p error.
    static std::shared_ptr<KeyValues> parse(const QString& text, QString* error = nullptr);

    /// First child with this key (case-insensitive), or nullptr.
    KeyValues* child(const QString& name) const;
    /// Value of a leaf child, or @p fallback.
    QString get(const QString& name, const QString& fallback = {}) const;
    /// Sets (or adds) a leaf child value.
    void set(const QString& name, const QString& value);
    /// Follows a '/'-separated path of section names.
    KeyValues* find(const QString& path) const;

    /// Serialises children of this node (use on the root) back to KV text.
    QString serialize(int indent = 0) const;
};

} // namespace d2cm
