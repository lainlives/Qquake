// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "ui/colorscheme.h"

#include "colorscheme/ColorScheme.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

namespace Qqk::Ui
{
namespace
{
const char *const ColorNames[TABLE_COLORS] = {
    "Foreground",
    "Background",
    "Color0",
    "Color1",
    "Color2",
    "Color3",
    "Color4",
    "Color5",
    "Color6",
    "Color7",
    "ForegroundIntense",
    "BackgroundIntense",
    "Color0Intense",
    "Color1Intense",
    "Color2Intense",
    "Color3Intense",
    "Color4Intense",
    "Color5Intense",
    "Color6Intense",
    "Color7Intense",
    "ForegroundFaint",
    "BackgroundFaint",
    "Color0Faint",
    "Color1Faint",
    "Color2Faint",
    "Color3Faint",
    "Color4Faint",
    "Color5Faint",
    "Color6Faint",
    "Color7Faint",
};

std::array<QColor, TABLE_COLORS> defaultTable()
{
    std::array<QColor, TABLE_COLORS> table {};
    for (int index = 0; index < TABLE_COLORS; ++index) {
        table[static_cast<std::size_t>(index)] = Konsole::ColorScheme::defaultTable[index];
    }
    return table;
}

QColor parseColor(const QVariant &value, const QColor &fallback)
{
    const QString text = value.toString().trimmed();
    if (text.isEmpty()) {
        return fallback;
    }

    QColor color = QColor::fromString(text);
    if (color.isValid()) {
        return color;
    }

    const QStringList parts = text.split(QLatin1Char(','));
    if (parts.size() >= 3) {
        color = QColor(parts.at(0).trimmed().toInt(), parts.at(1).trimmed().toInt(), parts.at(2).trimmed().toInt());
        if (color.isValid()) {
            return color;
        }
    }
    return fallback;
}
} // namespace

ColorSchemeStore &ColorSchemeStore::instance()
{
    static ColorSchemeStore store;
    return store;
}

ColorSchemeStore::ColorSchemeStore()
{
    QStringList directories;
    directories.append(QStringLiteral(":/qqk/color-schemes"));
    directories.append(QStandardPaths::locateAll(
        QStandardPaths::GenericDataLocation, QStringLiteral("qqk/color-schemes"), QStandardPaths::LocateDirectory));
    directories.append(QStandardPaths::locateAll(
        QStandardPaths::GenericDataLocation, QStringLiteral("konsole/color-schemes"), QStandardPaths::LocateDirectory));

    for (const QString &directory : std::as_const(directories)) {
        const QDir dir(directory);
        for (const QString &file : dir.entryList({QStringLiteral("*.colorscheme")}, QDir::Files, QDir::Name)) {
            const QString path = dir.filePath(file);
            const QString name = QFileInfo(file).completeBaseName();
            if (!m_paths.contains(name)) {
                m_paths.insert(name, path);
            }
        }
    }
}

QStringList ColorSchemeStore::names() const
{
    QStringList result = m_paths.keys();
    result.sort(Qt::CaseInsensitive);
    return result;
}

bool ColorSchemeStore::scheme(const QString &name, ColorSchemeData *out) const
{
    if (!out) {
        return false;
    }
    if (name.isEmpty() || !m_paths.contains(name)) {
        *out = defaultScheme();
        return !name.isEmpty() && m_paths.contains(name);
    }
    return load(m_paths.value(name), out);
}

ColorSchemeData ColorSchemeStore::defaultScheme() const
{
    ColorSchemeData result;
    result.name = QStringLiteral("Qquake Dark");
    result.description = result.name;
    result.table = defaultTable();
    result.foreground = result.table[0];
    result.background = result.table[1];

    const QString path = m_paths.value(QStringLiteral("QquakeDark"));
    if (!path.isEmpty() && load(path, &result)) {
        return result;
    }

    result.foreground = QColor(0xE6, 0xE6, 0xE6);
    result.background = QColor(0x10, 0x12, 0x16);
    return result;
}

bool ColorSchemeStore::load(const QString &path, ColorSchemeData *out) const
{
    QSettings settings(path, QSettings::IniFormat);
    if (settings.status() != QSettings::NoError) {
        return false;
    }

    ColorSchemeData result;
    result.name = QFileInfo(path).completeBaseName();
    result.table = defaultTable();
    result.description = settings.value(QStringLiteral("General/Description"), result.name).toString();

    for (int index = 0; index < TABLE_COLORS; ++index) {
        const QString group = QString::fromLatin1(ColorNames[index]);
        const QString key = group + QStringLiteral("/Color");
        if (settings.contains(key)) {
            result.table[static_cast<std::size_t>(index)] = parseColor(settings.value(key), result.table[static_cast<std::size_t>(index)]);
        }
    }

    result.foreground = result.table[0];
    result.background = result.table[1];
    *out = result;
    return true;
}
} // namespace Qqk::Ui
