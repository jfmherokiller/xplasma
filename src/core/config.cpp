// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/config.h"

#include "core/themefile.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace xpl {

QString xplasmarcPath()
{
    const QString own = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1String("/xplasmarc");
    if (!QFileInfo::exists(QStringLiteral("/.flatpak-info")))
        return own;
    const QString shared = qEnvironmentVariable("HOST_XDG_DATA_HOME", QDir::homePath() + QLatin1String("/.local/share"))
                           + QLatin1String("/xplasma/active/xplasmarc");
    return QFileInfo::exists(shared) ? shared : own;
}

std::pair<QString, QString> configuredTheme()
{
    const QString env = qEnvironmentVariable("XPLASMA_THEME");
    if (!env.isEmpty()) {
        const int colon = int(env.lastIndexOf(QLatin1Char(':')));
        if (colon > 0 && env.mid(colon + 1).endsWith(QLatin1String("_INI"), Qt::CaseInsensitive))
            return {env.left(colon), env.mid(colon + 1)};
        return {env, QString()};
    }
    QSettings settings(xplasmarcPath(), QSettings::IniFormat);
    settings.beginGroup(QStringLiteral("Theme"));
    return {settings.value(QStringLiteral("Path")).toString(), settings.value(QStringLiteral("Variant")).toString()};
}

Adjustments configuredAdjustments()
{
    QSettings settings(xplasmarcPath(), QSettings::IniFormat);
    // (Unquoted, QSettings reads "50,1,0" as a list.)
    auto read = [&](const char *key, const char *env) {
        if (const QString e = qEnvironmentVariable(env); !e.isEmpty())
            return e;
        const QVariant value = settings.value(QLatin1String(key));
        return value.userType() == QMetaType::QStringList ? value.toStringList().join(QLatin1Char(',')) : value.toString();
    };
    Adjustments a;
    a.tint = TintSpec::parse(read("Theme/Tint", "XPLASMA_TINT")).value_or(TintSpec());
    a.overrides = Overrides::parse(read("Theme/Overrides", "XPLASMA_OVERRIDES")).value_or(Overrides());
    return a;
}

std::optional<ClassicScheme> loadScheme(const QString &path)
{
    const auto file = ThemeFile::load(path);
    if (!file || !file->hasSection(u"Control Panel\\Colors"))
        return std::nullopt;
    ClassicScheme scheme = ClassicScheme::fromThemeFile(*file);
    bool ok = false;
    if (const int v = file->value(u"XPlasma", u"ScrollWidth").toInt(&ok); ok && v > 0 && v < 512)
        scheme.metrics.scrollWidth = scheme.metrics.scrollHeight = v;
    return scheme;
}

} // namespace xpl
