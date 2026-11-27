#pragma once
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

namespace d2cm {

/// Lightweight runtime translation system.
///
/// UI strings are written in English and wrapped with T(<english text>). Each
/// language is a JSON dictionary (resources/i18n/<code>.json) that maps the
/// English text to its translation; English is the fallback. The language
/// can be switched at runtime and the UI rebuilds itself on languageChanged().
class I18n : public QObject {
    Q_OBJECT
public:
    static I18n& instance();

    struct Language { QString code; QString nativeName; };
    QList<Language> available() const;

    /// Loads the dictionary for @p code ("en", "ru"). Unknown codes fall back to English.
    void setLanguage(const QString& code);
    QString language() const { return m_code; }

    /// Best match for the OS locale among available languages.
    QString systemDefault() const;

    QString translate(const QString& source) const;

    /// Loads a dictionary from a file path (used by tests).
    bool loadDictionary(const QString& path, QHash<QString, QString>* out) const;

Q_SIGNALS:
    void languageChanged(const QString& code);

private:
    I18n() = default;
    QString m_code = QStringLiteral("en");
    QHash<QString, QString> m_dict;
};

} // namespace d2cm

/// Translate a UI string.
inline QString T(const char* source)
{
    return d2cm::I18n::instance().translate(QString::fromUtf8(source));
}
