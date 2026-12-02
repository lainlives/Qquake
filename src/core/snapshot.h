// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QByteArray>
#include <QByteArrayView>

namespace Qqk::Core
{
/**
 * Removes side-effecting sequences from a raw terminal replay.
 *
 * M1 snapshot replay is the captured PTY stream. This strips BEL and OSC
 * sequences (title, clipboard, notifications, hyperlinks) while preserving
 * SGR, cursor movement, and mode changes. An incomplete trailing OSC is
 * dropped rather than emitted.
 */
QByteArray sanitizeSnapshot(QByteArrayView bytes);
} // namespace Qqk::Core
