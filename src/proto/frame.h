// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QtGlobal>

#include <optional>

namespace Qqk::Proto
{
/** Maximum value of the 32-bit frame length field, including the type byte. */
inline constexpr quint32 MaxFrameLength = 16U * 1024U * 1024U;

/** Bytes in the fixed part of a frame: 4-byte length plus 1-byte type. */
inline constexpr qsizetype FrameHeaderSize = 5;

enum class FrameType : quint8 {
    Json = 0x01,
    Data = 0x02,
    Snapshot = 0x03,
    Input = 0x04,
};

enum class DecodeError {
    None,
    NeedMoreData,
    LengthTooSmall,
    LengthTooLarge,
    UnknownType,
};

struct Frame {
    FrameType type = FrameType::Json;
    QByteArray payload;
};

struct DecodeResult {
    std::optional<Frame> frame;
    qsizetype consumed = 0;
    DecodeError error = DecodeError::NeedMoreData;
};

constexpr bool isKnownFrameType(FrameType type)
{
    switch (type) {
    case FrameType::Json:
    case FrameType::Data:
    case FrameType::Snapshot:
    case FrameType::Input:
        return true;
    }
    return false;
}

constexpr const char *toString(FrameType type)
{
    switch (type) {
    case FrameType::Json:
        return "json";
    case FrameType::Data:
        return "data";
    case FrameType::Snapshot:
        return "snapshot";
    case FrameType::Input:
        return "input";
    }
    return "unknown";
}

constexpr const char *toString(DecodeError error)
{
    switch (error) {
    case DecodeError::None:
        return "none";
    case DecodeError::NeedMoreData:
        return "need-more-data";
    case DecodeError::LengthTooSmall:
        return "length-too-small";
    case DecodeError::LengthTooLarge:
        return "length-too-large";
    case DecodeError::UnknownType:
        return "unknown-type";
    }
    return "unknown";
}

/**
 * Encodes one frame. Returns std::nullopt when the payload cannot fit in the
 * protocol's 32-bit length field.
 */
std::optional<QByteArray> encode(FrameType type, QByteArrayView payload);

/**
 * Decodes the first frame in buffer.
 *
 * NeedMoreData means the caller should read more bytes and retry. Any other
 * error is fatal for the connection. On success, consumed is the number of
 * bytes belonging to the decoded frame.
 */
DecodeResult decode(QByteArrayView buffer);
} // namespace Qqk::Proto
