// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QtGlobal>

#include <optional>

namespace Qqk::Proto
{
QJsonObject makeResponse(qint64 id, const QJsonObject &result);
QJsonObject makeError(qint64 id, const QString &code, const QString &message, bool fatal = false, const QJsonObject &data = {});
QJsonObject makeEvent(const QString &event, const QJsonObject &data = {});

QByteArray encodeJson(const QJsonObject &object);

QJsonArray serverCapabilities();
QJsonObject serverLimits();

/** Prefixes a binary payload with its big-endian pane id. */
QByteArray panePayload(quint32 paneId, QByteArrayView bytes);

/** Reads the pane id at the start of a binary frame payload. */
std::optional<quint32> readPaneId(QByteArrayView payload);
} // namespace Qqk::Proto
