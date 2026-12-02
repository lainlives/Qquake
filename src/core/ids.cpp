// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/ids.h"

#include <QDateTime>
#include <QRandomGenerator>

#include <array>

namespace Qqk::Core
{
namespace
{
constexpr char CrockfordAlphabet[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

int alphabetIndex(QChar character)
{
    for (int index = 0; index < 32; ++index) {
        if (character == QLatin1Char(CrockfordAlphabet[index])) {
            return index;
        }
    }
    return -1;
}
} // namespace

QString makeUlid()
{
    const quint64 timestamp = static_cast<quint64>(QDateTime::currentMSecsSinceEpoch());
    std::array<char, 26> encoded {};

    quint64 timeRemaining = timestamp;
    for (int index = 9; index >= 0; --index) {
        encoded[static_cast<std::size_t>(index)] = CrockfordAlphabet[timeRemaining & 0x1FU];
        timeRemaining >>= 5;
    }

    std::array<quint8, 10> randomness {};
    for (quint8 &byte : randomness) {
        byte = static_cast<quint8>(QRandomGenerator::system()->generate() & 0xFFU);
    }

    for (int half = 0; half < 2; ++half) {
        quint64 value = 0;
        for (int index = 0; index < 5; ++index) {
            value = (value << 8) | randomness[static_cast<std::size_t>(half * 5 + index)];
        }
        for (int index = 7; index >= 0; --index) {
            encoded[static_cast<std::size_t>(10 + half * 8 + index)] = CrockfordAlphabet[value & 0x1FU];
            value >>= 5;
        }
    }

    return QString::fromLatin1(encoded.data(), static_cast<int>(encoded.size()));
}

bool isValidUlid(const QString &value)
{
    if (value.size() != 26) {
        return false;
    }
    if (value.at(0) > QLatin1Char('7')) {
        return false;
    }
    for (const QChar character : value) {
        if (alphabetIndex(character) < 0) {
            return false;
        }
    }
    return true;
}
} // namespace Qqk::Core
