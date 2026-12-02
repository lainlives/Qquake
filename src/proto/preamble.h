// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QByteArray>
#include <QtGlobal>

namespace Qqk::Proto
{
/**
 * Ten-byte marker written by the remote bridge before protocol frames.
 * The client discards shell startup noise until it sees this sequence.
 */
inline constexpr char BridgePreambleData[] = {'\0', 'Q', 'Q', 'K', 'P', 'R', 'O', 'T', 'O', '\x01'};
inline constexpr qsizetype BridgePreambleSize = sizeof(BridgePreambleData);

inline QByteArray bridgePreamble()
{
    return QByteArray(BridgePreambleData, BridgePreambleSize);
}
} // namespace Qqk::Proto
