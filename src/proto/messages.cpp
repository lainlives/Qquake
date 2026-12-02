// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "proto/messages.h"

#include <QJsonDocument>

namespace Qqk::Proto
{
namespace
{
void appendBigEndian32(QByteArray &out, quint32 value)
{
    out.append(static_cast<char>((value >> 24) & 0xFFU));
    out.append(static_cast<char>((value >> 16) & 0xFFU));
    out.append(static_cast<char>((value >> 8) & 0xFFU));
    out.append(static_cast<char>(value & 0xFFU));
}
} // namespace

QJsonObject makeResponse(qint64 id, const QJsonObject &result)
{
    QJsonObject response;
    response.insert(QStringLiteral("id"), id);
    response.insert(QStringLiteral("ok"), true);
    response.insert(QStringLiteral("result"), result);
    return response;
}

QJsonObject makeError(qint64 id, const QString &code, const QString &message, bool fatal, const QJsonObject &data)
{
    QJsonObject error;
    error.insert(QStringLiteral("code"), code);
    error.insert(QStringLiteral("message"), message);
    error.insert(QStringLiteral("fatal"), fatal);
    if (!data.isEmpty()) {
        error.insert(QStringLiteral("data"), data);
    }

    QJsonObject response;
    response.insert(QStringLiteral("id"), id);
    response.insert(QStringLiteral("ok"), false);
    response.insert(QStringLiteral("error"), error);
    return response;
}

QJsonObject makeEvent(const QString &event, const QJsonObject &data)
{
    QJsonObject object;
    object.insert(QStringLiteral("event"), event);
    object.insert(QStringLiteral("data"), data);
    return object;
}

QByteArray encodeJson(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QJsonArray serverCapabilities()
{
    return QJsonArray {
        QStringLiteral("ansi-snapshot"),
        QStringLiteral("truecolor"),
        QStringLiteral("mouse"),
        QStringLiteral("clipboard-read"),
        QStringLiteral("control"),
        QStringLiteral("resize-policy"),
    };
}

QJsonObject serverLimits()
{
    QJsonObject limits;
    limits.insert(QStringLiteral("max_frame"), 16777216);
    limits.insert(QStringLiteral("max_json"), 1048576);
    limits.insert(QStringLiteral("max_data_chunk"), 65536);
    limits.insert(QStringLiteral("max_snapshot_chunk"), 262144);
    limits.insert(QStringLiteral("max_cols"), 1000);
    limits.insert(QStringLiteral("max_rows"), 1000);
    limits.insert(QStringLiteral("max_history"), 1000000);
    limits.insert(QStringLiteral("max_tabs"), 256);
    limits.insert(QStringLiteral("max_panes_per_tab"), 64);
    limits.insert(QStringLiteral("max_connections"), 32);
    return limits;
}

QByteArray panePayload(quint32 paneId, QByteArrayView bytes)
{
    QByteArray payload;
    payload.reserve(4 + bytes.size());
    appendBigEndian32(payload, paneId);
    if (!bytes.isEmpty()) {
        payload.append(bytes.data(), bytes.size());
    }
    return payload;
}

std::optional<quint32> readPaneId(QByteArrayView payload)
{
    if (payload.size() < 4) {
        return std::nullopt;
    }

    const auto *data = reinterpret_cast<const quint8 *>(payload.data());
    const quint32 paneId = (static_cast<quint32>(data[0]) << 24) | (static_cast<quint32>(data[1]) << 16)
                           | (static_cast<quint32>(data[2]) << 8) | static_cast<quint32>(data[3]);
    return paneId;
}
} // namespace Qqk::Proto
