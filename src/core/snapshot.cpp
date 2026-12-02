// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/snapshot.h"

namespace Qqk::Core
{
QByteArray sanitizeSnapshot(QByteArrayView bytes)
{
    QByteArray sanitized;
    sanitized.reserve(bytes.size());

    qsizetype index = 0;
    while (index < bytes.size()) {
        const char byte = bytes.at(index);

        if (byte == '\a') {
            ++index;
            continue;
        }

        if (byte == '\x1b' && index + 1 < bytes.size() && bytes.at(index + 1) == ']') {
            qsizetype terminator = index + 2;
            bool terminated = false;
            while (terminator < bytes.size()) {
                if (bytes.at(terminator) == '\a') {
                    ++terminator;
                    terminated = true;
                    break;
                }
                if (bytes.at(terminator) == '\x1b' && terminator + 1 < bytes.size() && bytes.at(terminator + 1) == '\\') {
                    terminator += 2;
                    terminated = true;
                    break;
                }
                ++terminator;
            }

            if (!terminated) {
                break;
            }
            index = terminator;
            continue;
        }

        sanitized.append(byte);
        ++index;
    }

    return sanitized;
}
} // namespace Qqk::Core
