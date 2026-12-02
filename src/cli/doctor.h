// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QString>

namespace Qqk::Cli
{
/** Prints diagnostics for the local daemon socket and runtime environment. */
int runDoctor(const QString &socketPath);
} // namespace Qqk::Cli
