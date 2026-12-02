// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "ui/keyboardlayout.h"

#include "keyboardtranslator/KeyboardTranslator.h"
#include "keyboardtranslator/KeyboardTranslatorReader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

#include <utility>

namespace Qqk::Ui
{
KeyboardLayoutStore &KeyboardLayoutStore::instance()
{
    static KeyboardLayoutStore store;
    return store;
}

KeyboardLayoutStore::KeyboardLayoutStore()
{
    QStringList directories;
    directories.append(QStringLiteral(":/qqk/keyboard-layouts"));
    directories.append(QStandardPaths::locateAll(
        QStandardPaths::GenericDataLocation, QStringLiteral("qqk/keyboard-layouts"), QStandardPaths::LocateDirectory));
    directories.append(QStandardPaths::locateAll(
        QStandardPaths::GenericDataLocation, QStringLiteral("konsole/keyboard-layouts"), QStandardPaths::LocateDirectory));

    for (const QString &directory : std::as_const(directories)) {
        const QDir dir(directory);
        for (const QString &file : dir.entryList({QStringLiteral("*.keytab")}, QDir::Files, QDir::Name)) {
            const QString name = QFileInfo(file).completeBaseName();
            if (!m_paths.contains(name)) {
                m_paths.insert(name, dir.filePath(file));
            }
        }
    }
}

KeyboardLayoutStore::~KeyboardLayoutStore()
{
    qDeleteAll(m_translators);
}

QStringList KeyboardLayoutStore::names() const
{
    QStringList result = m_paths.keys();
    result.sort(Qt::CaseInsensitive);
    return result;
}

const Konsole::KeyboardTranslator *KeyboardLayoutStore::translator(const QString &name)
{
    if (name.isEmpty()) {
        return defaultTranslator();
    }
    if (m_translators.contains(name)) {
        return m_translators.value(name);
    }
    if (!m_paths.contains(name)) {
        return nullptr;
    }

    Konsole::KeyboardTranslator *loaded = load(m_paths.value(name), name);
    if (loaded) {
        m_translators.insert(name, loaded);
    }
    return loaded;
}

const Konsole::KeyboardTranslator *KeyboardLayoutStore::defaultTranslator()
{
    return translator(QStringLiteral("default"));
}

Konsole::KeyboardTranslator *KeyboardLayoutStore::load(const QString &path, const QString &name)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return nullptr;
    }

    Konsole::KeyboardTranslator *translator = new Konsole::KeyboardTranslator(name);
    Konsole::KeyboardTranslatorReader reader(&file);
    translator->setDescription(reader.description());
    while (reader.hasNextEntry()) {
        translator->addEntry(reader.nextEntry());
    }

    if (reader.parseError()) {
        delete translator;
        return nullptr;
    }
    return translator;
}
} // namespace Qqk::Ui
