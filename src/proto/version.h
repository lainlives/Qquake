// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QtGlobal>

namespace Qqk::Proto
{
inline constexpr quint16 ProtocolMajor = 1;
inline constexpr quint16 ProtocolMinor = 0;

static_assert(ProtocolMajor == 1, "Use docs/protocol.md and bump the document when changing the protocol major.");
} // namespace Qqk::Proto
