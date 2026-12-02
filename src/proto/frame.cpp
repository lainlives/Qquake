// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "proto/frame.h"

#include <utility>

namespace Qqk::Proto
{
namespace
{
constexpr quint32 readBigEndian32(const quint8 *data)
{
    return (static_cast<quint32>(data[0]) << 24) | (static_cast<quint32>(data[1]) << 16) | (static_cast<quint32>(data[2]) << 8)
           | static_cast<quint32>(data[3]);
}

void appendBigEndian32(QByteArray &out, quint32 value)
{
    out.append(static_cast<char>((value >> 24) & 0xFFU));
    out.append(static_cast<char>((value >> 16) & 0xFFU));
    out.append(static_cast<char>((value >> 8) & 0xFFU));
    out.append(static_cast<char>(value & 0xFFU));
}
} // namespace

std::optional<QByteArray> encode(FrameType type, QByteArrayView payload)
{
    if (!isKnownFrameType(type)) {
        return std::nullopt;
    }

    constexpr qsizetype MaxPayloadLength = static_cast<qsizetype>(MaxFrameLength) - 1;
    if (payload.size() > MaxPayloadLength) {
        return std::nullopt;
    }

    const auto length = static_cast<quint32>(payload.size()) + 1U;

    QByteArray frame;
    frame.reserve(4 + static_cast<qsizetype>(length));
    appendBigEndian32(frame, length);
    frame.append(static_cast<char>(type));
    if (!payload.isEmpty()) {
        frame.append(payload.data(), payload.size());
    }
    return frame;
}

DecodeResult decode(QByteArrayView buffer)
{
    if (buffer.size() < 4) {
        return {std::nullopt, 0, DecodeError::NeedMoreData};
    }

    const auto *bytes = reinterpret_cast<const quint8 *>(buffer.data());
    const quint32 length = readBigEndian32(bytes);

    if (length == 0) {
        return {std::nullopt, 0, DecodeError::LengthTooSmall};
    }
    if (length > MaxFrameLength) {
        return {std::nullopt, 0, DecodeError::LengthTooLarge};
    }

    if (buffer.size() < FrameHeaderSize) {
        return {std::nullopt, 0, DecodeError::NeedMoreData};
    }

    const auto type = static_cast<FrameType>(bytes[4]);
    if (!isKnownFrameType(type)) {
        return {std::nullopt, 0, DecodeError::UnknownType};
    }

    const auto totalSize = static_cast<qsizetype>(4U + length);
    if (buffer.size() < totalSize) {
        return {std::nullopt, 0, DecodeError::NeedMoreData};
    }

    Frame frame;
    frame.type = type;
    frame.payload = buffer.sliced(FrameHeaderSize, static_cast<qsizetype>(length) - 1).toByteArray();

    return {std::move(frame), totalSize, DecodeError::None};
}
} // namespace Qqk::Proto
