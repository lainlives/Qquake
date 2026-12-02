// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "core/sessionprofile.h"

#include <QString>
#include <QStringList>

namespace Qqk::Core
{
/** Returns available Konsole-compatible profile names, including "default". */
QStringList profileNames();

/**
 * Loads a profile by file base name from Qquake/Konsole data directories.
 * Empty or "default" returns the built-in profile.
 */
bool loadProfile(const QString &name, SessionProfile *profile, QString *error = nullptr);
} // namespace Qqk::Core
