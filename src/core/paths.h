// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QString>

namespace Qqk::Core
{
/** Practical limit that keeps the path below the Linux sun_path limit. */
inline constexpr int MaxSocketPathLength = 100;

/**
 * Resolves the daemon socket path: QQK_SOCKET if set, otherwise
 * $XDG_RUNTIME_DIR/qqk/daemon.sock. Returns an empty string and sets error on
 * failure.
 */
QString defaultSocketPath(QString *error = nullptr);

/** Creates and secures the directory containing socketPath. */
bool ensureSocketDirectory(const QString &socketPath, QString *error = nullptr);

/** Returns the singleton lock path next to the socket. */
QString daemonLockPath(const QString &socketPath);
} // namespace Qqk::Core
