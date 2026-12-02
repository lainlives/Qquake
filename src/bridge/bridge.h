// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QString>

namespace Qqk::Bridge
{
/** Runs the stdin/stdout to Unix-socket relay used over SSH. */
int run(const QString &socketPath);
} // namespace Qqk::Bridge
