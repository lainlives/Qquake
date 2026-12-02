// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QColor>

#include "../characters/CharacterColor.h"

namespace Konsole
{
/**
 * Minimal palette surface needed by the terminal core. Qquake's client-side
 * theme work extends this with the full Konsole color-scheme implementation.
 */
class ColorScheme
{
public:
    static const QColor defaultTable[TABLE_COLORS];
};
} // namespace Konsole
