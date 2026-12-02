// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "characters/CharacterColor.h"

#include <QColor>
#include <QHash>
#include <QString>
#include <QStringList>

#include <array>

namespace Qqk::Ui
{
struct ColorSchemeData {
    QString name;
    QString description;
    QColor foreground;
    QColor background;
    std::array<QColor, TABLE_COLORS> table;
};

/** Loads Konsole-compatible .colorscheme files from Qquake/Konsole data dirs. */
class ColorSchemeStore
{
public:
    static ColorSchemeStore &instance();

    QStringList names() const;
    bool scheme(const QString &name, ColorSchemeData *out) const;
    ColorSchemeData defaultScheme() const;

private:
    ColorSchemeStore();
    bool load(const QString &path, ColorSchemeData *out) const;

    QHash<QString, QString> m_paths;
};
} // namespace Qqk::Ui
