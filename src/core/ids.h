// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QString>

namespace Qqk::Core
{
/** Generates a 26-character Crockford base32 ULID. */
QString makeUlid();

/** Returns true for a syntactically valid 26-character ULID. */
bool isValidUlid(const QString &value);
} // namespace Qqk::Core
