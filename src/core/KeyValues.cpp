#include "KeyValues.h"

#include <QStringList>

namespace d2cm {

namespace {

struct Lexer {
    const QString& s;
    int i = 0;
    int line = 1;

    enum class Tok { End, String, Open, Close, Error };

    void skipSpaceAndComments()
    {
        while (i < s.size()) {
            const QChar c = s[i];
            if (c == QLatin1Char('\n')) { ++line; ++i; }
            else if (c.isSpace()) ++i;
            else if (c == QLatin1Char('/') && i + 1 < s.size() && s[i + 1] == QLatin1Char('/')) {
                while (i < s.size() && s[i] != QLatin1Char('\n')) ++i;
            } else break;
        }
    }

    Tok next(QString* out)
    {
        for (;;) {
            skipSpaceAndComments();
            if (i >= s.size()) return Tok::End;
            const QChar c = s[i];
            if (c == QLatin1Char('{')) { ++i; return Tok::Open; }
            if (c == QLatin1Char('}')) { ++i; return Tok::Close; }
            if (c == QLatin1Char('[')) {
                // Platform conditional such as [$WIN32]: ignored (applies everywhere).
                while (i < s.size() && s[i] != QLatin1Char(']')) ++i;
                ++i;
                continue;
            }
            if (c == QLatin1Char('"')) {
                ++i;
                QString v;
                while (i < s.size() && s[i] != QLatin1Char('"')) {
                    if (s[i] == QLatin1Char('\\') && i + 1 < s.size()) {
                        const QChar e = s[i + 1];
                        if (e == QLatin1Char('n')) v += QLatin1Char('\n');
                        else if (e == QLatin1Char('t')) v += QLatin1Char('\t');
                        else if (e == QLatin1Char('\\') || e == QLatin1Char('"')) v += e;
                        else { v += s[i]; v += e; }
                        i += 2;
                        continue;
                    }
                    if (s[i] == QLatin1Char('\n')) ++line;
                    v += s[i++];
                }
                if (i >= s.size()) return Tok::Error;
                ++i;
                *out = v;
                return Tok::String;
            }
            // Unquoted token
            QString v;
            while (i < s.size() && !s[i].isSpace() && s[i] != QLatin1Char('{') &&
                   s[i] != QLatin1Char('}') && s[i] != QLatin1Char('"'))
                v += s[i++];
            *out = v;
            return Tok::String;
        }
    }
};

bool parseBody(Lexer& lx, KeyValues& parent, bool expectClose, QString* error, int depth)
{
    if (depth > 64) {
        if (error) *error = QStringLiteral("Nesting too deep");
        return false;
    }
    for (;;) {
        QString key;
        Lexer::Tok t = lx.next(&key);
        if (t == Lexer::Tok::End) {
            if (expectClose && error) *error = QStringLiteral("Unexpected end of file (missing '}')");
            return !expectClose;
        }
        if (t == Lexer::Tok::Close) {
            if (!expectClose) {
                if (error) *error = QStringLiteral("Unexpected '}' at line %1").arg(lx.line);
                return false;
            }
            return true;
        }
        if (t != Lexer::Tok::String) {
            if (error) *error = QStringLiteral("Expected key at line %1").arg(lx.line);
            return false;
        }
        auto node = std::make_shared<KeyValues>();
        node->key = key;
        QString value;
        t = lx.next(&value);
        if (t == Lexer::Tok::Open) {
            node->isSection = true;
            if (!parseBody(lx, *node, true, error, depth + 1)) return false;
        } else if (t == Lexer::Tok::String) {
            node->value = value;
        } else {
            if (error) *error = QStringLiteral("Expected value for '%1' at line %2").arg(key).arg(lx.line);
            return false;
        }
        parent.children.append(node);
    }
}

QString quote(const QString& s)
{
    QString e = s;
    e.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    e.replace(QLatin1Char('"'), QLatin1String("\\\""));
    return QLatin1Char('"') + e + QLatin1Char('"');
}

} // namespace

std::shared_ptr<KeyValues> KeyValues::parse(const QString& text, QString* error)
{
    auto root = std::make_shared<KeyValues>();
    root->isSection = true;
    Lexer lx{text};
    if (!parseBody(lx, *root, false, error, 0)) return nullptr;
    return root;
}

KeyValues* KeyValues::child(const QString& name) const
{
    for (const auto& c : children)
        if (c->key.compare(name, Qt::CaseInsensitive) == 0) return c.get();
    return nullptr;
}

QString KeyValues::get(const QString& name, const QString& fallback) const
{
    const KeyValues* c = child(name);
    return (c && !c->isSection) ? c->value : fallback;
}

void KeyValues::set(const QString& name, const QString& v)
{
    if (KeyValues* c = child(name)) {
        c->isSection = false;
        c->children.clear();
        c->value = v;
        return;
    }
    auto n = std::make_shared<KeyValues>();
    n->key = name;
    n->value = v;
    children.append(n);
}

KeyValues* KeyValues::find(const QString& path) const
{
    const KeyValues* cur = this;
    for (const QString& part : path.split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
        cur = cur->child(part);
        if (!cur) return nullptr;
    }
    return const_cast<KeyValues*>(cur);
}

QString KeyValues::serialize(int indent) const
{
    QString out;
    const QString pad(indent, QLatin1Char('\t'));
    for (const auto& c : children) {
        if (c->isSection) {
            out += pad + quote(c->key) + QLatin1Char('\n') + pad + QLatin1String("{\n");
            out += c->serialize(indent + 1);
            out += pad + QLatin1String("}\n");
        } else {
            out += pad + quote(c->key) + QLatin1String("\t\t") + quote(c->value) + QLatin1Char('\n');
        }
    }
    return out;
}

} // namespace d2cm
