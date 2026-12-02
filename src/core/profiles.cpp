// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/profiles.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace Qqk::Core
{
namespace
{
QHash<QString, QString> discoverProfiles()
{
    QStringList directories;
    directories.append(
        QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, QStringLiteral("qqk/profiles"), QStandardPaths::LocateDirectory));
    directories.append(
        QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, QStringLiteral("konsole"), QStandardPaths::LocateDirectory));

    QHash<QString, QString> profiles;
    for (const QString &directory : std::as_const(directories)) {
        const QDir dir(directory);
        for (const QString &file : dir.entryList({QStringLiteral("*.profile")}, QDir::Files, QDir::Name)) {
            const QString name = QFileInfo(file).completeBaseName();
            if (!profiles.contains(name)) {
                profiles.insert(name, dir.filePath(file));
            }
        }
    }
    return profiles;
}

QStringList splitShellCommand(const QString &command)
{
    QStringList result;
    QString current;
    QChar quote;

    for (int index = 0; index < command.size(); ++index) {
        const QChar character = command.at(index);
        if (character == QLatin1Char('\\') && quote != QLatin1Char('\'')) {
            if (index + 1 < command.size()) {
                current.append(command.at(++index));
            }
            continue;
        }
        if (!quote.isNull()) {
            if (character == quote) {
                quote = QChar();
            } else {
                current.append(character);
            }
            continue;
        }
        if (character == QLatin1Char('\'') || character == QLatin1Char('"')) {
            quote = character;
        } else if (character.isSpace()) {
            if (!current.isEmpty()) {
                result.append(current);
                current.clear();
            }
        } else {
            current.append(character);
        }
    }

    if (!current.isEmpty()) {
        result.append(current);
    }
    return result;
}

QStringList parseEnvironment(const QVariant &value)
{
    QStringList environment = value.toStringList();
    if (environment.size() == 1) {
        const QString joined = environment.first().trimmed();
        if (joined.contains(QLatin1Char(','))) {
            environment = joined.split(QLatin1Char(','), Qt::SkipEmptyParts);
        } else if (joined.contains(QLatin1Char(' '))) {
            environment = joined.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        }
    }

    QStringList result;
    for (const QString &entry : std::as_const(environment)) {
        const QString trimmed = entry.trimmed();
        if (!trimmed.isEmpty()) {
            result.append(trimmed);
        }
    }
    return result;
}
} // namespace

QStringList profileNames()
{
    QStringList names = discoverProfiles().keys();
    names.sort(Qt::CaseInsensitive);
    if (!names.contains(QStringLiteral("default"))) {
        names.prepend(QStringLiteral("default"));
    }
    return names;
}

bool loadProfile(const QString &name, SessionProfile *profile, QString *error)
{
    if (!profile) {
        return false;
    }

    if (name.isEmpty() || name == QStringLiteral("default")) {
        *profile = defaultSessionProfile();
        return true;
    }

    const QHash<QString, QString> profiles = discoverProfiles();
    if (!profiles.contains(name)) {
        if (error) {
            *error = QStringLiteral("unknown profile: %1").arg(name);
        }
        return false;
    }

    QSettings settings(profiles.value(name), QSettings::IniFormat);
    if (settings.status() != QSettings::NoError) {
        if (error) {
            *error = QStringLiteral("cannot read profile: %1").arg(name);
        }
        return false;
    }

    SessionProfile loaded = defaultSessionProfile();
    loaded.name = name;

    const auto readValue = [&settings](const QString &key) {
        QVariant value = settings.value(QStringLiteral("General/") + key);
        if (!value.isValid()) {
            value = settings.value(key);
        }
        return value;
    };

    const QString command = readValue(QStringLiteral("Command")).toString().trimmed();
    if (!command.isEmpty()) {
        const QStringList parts = splitShellCommand(command);
        if (!parts.isEmpty()) {
            loaded.program = parts.first();
            loaded.arguments = parts.mid(1);
        }
    }

    const QString directory = readValue(QStringLiteral("Directory")).toString();
    if (!directory.isEmpty()) {
        loaded.workingDirectory = directory;
    }

    const QStringList environment = parseEnvironment(readValue(QStringLiteral("Environment")));
    if (!environment.isEmpty()) {
        loaded.environment = environment;
    }

    *profile = loaded;
    return true;
}
} // namespace Qqk::Core
