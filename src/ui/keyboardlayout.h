// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

namespace Konsole
{
class KeyboardTranslator;
}

namespace Qqk::Ui
{
/** Loads Konsole-compatible .keytab files for client-side input encoding. */
class KeyboardLayoutStore
{
public:
    static KeyboardLayoutStore &instance();

    QStringList names() const;
    const Konsole::KeyboardTranslator *translator(const QString &name);
    const Konsole::KeyboardTranslator *defaultTranslator();

    ~KeyboardLayoutStore();

private:
    KeyboardLayoutStore();
    Konsole::KeyboardTranslator *load(const QString &path, const QString &name);

    QHash<QString, QString> m_paths;
    QHash<QString, Konsole::KeyboardTranslator *> m_translators;
};
} // namespace Qqk::Ui
