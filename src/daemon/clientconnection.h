// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "proto/frame.h"

#include <QByteArray>
#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QSize>
#include <QString>

namespace Qqk::Core
{
class Workspace;
}

namespace Qqk::Daemon
{
/**
 * One attached local client. Owns the QLocalSocket and translates framed
 * protocol messages into workspace operations.
 */
class ClientConnection : public QObject
{
    Q_OBJECT

public:
    explicit ClientConnection(QLocalSocket *socket, Qqk::Core::Workspace *workspace, QObject *parent = nullptr);
    ~ClientConnection() override;

    void start();
    void close();

    bool isAttached() const;
    QString connectionId() const;

    void sendEvent(const QString &event, const QJsonObject &data = {});
    void sendData(quint32 paneId, const QByteArray &data);
    void sendSnapshot(quint32 paneId);

Q_SIGNALS:
    void closed(ClientConnection *connection);

private Q_SLOTS:
    void onReadyRead();
    void onDisconnected();
    void onErrorOccurred(QLocalSocket::LocalSocketError error);

private:
    void processBuffer();
    void handleJson(const QByteArray &payload);
    void handleRequest(qint64 id, const QString &operation, const QJsonObject &params);
    void handleInput(QByteArrayView payload);
    void sendJson(const QJsonObject &object);
    void sendFrame(Proto::FrameType type, QByteArrayView payload);
    void sendResponse(qint64 id, const QJsonObject &result);
    void sendError(qint64 id, const QString &code, const QString &message, bool fatal = false, const QJsonObject &data = {});
    void rejectInput(quint32 paneId, const QString &reason);

    QLocalSocket *m_socket;
    Qqk::Core::Workspace *m_workspace;
    QByteArray m_buffer;
    QString m_connectionId;
    QString m_role = QStringLiteral("control");
    QSize m_size;
    bool m_helloDone = false;
    bool m_attached = false;
    bool m_closed = false;
};
} // namespace Qqk::Daemon
