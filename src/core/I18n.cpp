#include "I18n.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>

namespace d2cm {

I18n& I18n::instance()
{
    static I18n s;
    return s;
}

QList<I18n::Language> I18n::available() const
{
    return {{QStringLiteral("en"), QStringLiteral("English")},
            {QStringLiteral("ru"), QStringLiteral("Русский")}};
}

QString I18n::systemDefault() const
{
    const QString sys = QLocale::system().name().left(2).toLower();
    for (const auto& l : available())
        if (l.code == sys) return sys;
    return QStringLiteral("en");
}

bool I18n::loadDictionary(const QString& path, QHash<QString, QString>* out) const
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;
    const QJsonObject obj = doc.object();
    out->clear();
    for (auto it = obj.begin(); it != obj.end(); ++it)
        if (it.value().isString() && !it.value().toString().isEmpty())
            out->insert(it.key(), it.value().toString());
    return true;
}

void I18n::setLanguage(const QString& code)
{
    QString c = code;
    bool known = false;
    for (const auto& l : available()) known = known || l.code == c;
    if (!known) c = QStringLiteral("en");

    m_dict.clear();
    if (c != QLatin1String("en"))
        loadDictionary(QStringLiteral(":/i18n/%1.json").arg(c), &m_dict);
    const bool changed = c != m_code;
    m_code = c;
    if (changed) Q_EMIT languageChanged(m_code);
}

QString I18n::translate(const QString& source) const
{
    const auto it = m_dict.constFind(source);
    return it == m_dict.constEnd() ? source : *it;
}

} // namespace d2cm
