// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "client/connection.h"

#include "proto/messages.h"
#include "proto/version.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QUuid>

namespace Qqk::Client
{
Connection::Connection(QString socketPath, QObject *parent)
    : QObject(parent), m_socketPath(std::move(socketPath)), m_clientId(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    connect(&m_socket, &QLocalSocket::connected, this, &Connection::onConnected);
    connect(&m_socket, &QLocalSocket::readyRead, this, &Connection::onReadyRead);
    connect(&m_socket, &QLocalSocket::disconnected, this, &Connection::onDisconnected);
    connect(&m_socket, &QLocalSocket::errorOccurred, this, &Connection::onErrorOccurred);
}

Connection::~Connection() = default;

void Connection::start()
{
    if (m_socket.state() != QLocalSocket::UnconnectedState) {
        return;
    }
    m_socket.connectToServer(m_socketPath);
}

void Connection::stop()
{
    m_socket.disconnectFromServer();
    m_attached = false;
}

Qqk::Core::TerminalModel *Connection::model()
{
    return &m_model;
}

QString Connection::socketPath() const
{
    return m_socketPath;
}

bool Connection::isAttached() const
{
    return m_attached;
}

void Connection::sendInput(const QByteArray &data)
{
    if (!m_attached || m_paneId == 0 || data.isEmpty()) {
        return;
    }
    sendFrame(Proto::FrameType::Input, Proto::panePayload(m_paneId, data));
}

void Connection::sendResize(const QSize &size)
{
    if (!m_attached) {
        return;
    }

    m_size = size;

    QJsonObject sizeObject;
    sizeObject.insert(QStringLiteral("cols"), size.width());
    sizeObject.insert(QStringLiteral("rows"), size.height());

    QJsonObject params;
    params.insert(QStringLiteral("size"), sizeObject);

    QJsonObject request;
    request.insert(QStringLiteral("id"), m_nextRequestId++);
    request.insert(QStringLiteral("op"), QStringLiteral("resize"));
    request.insert(QStringLiteral("params"), params);
    sendJson(request);
}

void Connection::requestSize(const QSize &size)
{
    m_size = size;
    if (m_attached) {
        sendResize(size);
    }
}

void Connection::onConnected()
{
    QJsonObject proto;
    proto.insert(QStringLiteral("major"), Proto::ProtocolMajor);
    proto.insert(QStringLiteral("minor"), Proto::ProtocolMinor);

    QJsonObject client;
    client.insert(QStringLiteral("id"), m_clientId);
    client.insert(QStringLiteral("name"), QStringLiteral("qqk"));
    client.insert(QStringLiteral("version"), QCoreApplication::applicationVersion());
    client.insert(QStringLiteral("platform"), QStringLiteral("linux"));

    QJsonObject params;
    params.insert(QStringLiteral("proto"), proto);
    params.insert(QStringLiteral("client"), client);
    params.insert(QStringLiteral("capabilities"),
                  QJsonArray {QStringLiteral("ansi-snapshot"), QStringLiteral("truecolor"), QStringLiteral("control")});

    QJsonObject hello;
    m_helloRequestId = m_nextRequestId++;
    hello.insert(QStringLiteral("id"), m_helloRequestId);
    hello.insert(QStringLiteral("op"), QStringLiteral("hello"));
    hello.insert(QStringLiteral("params"), params);
    sendJson(hello);
}

void Connection::onReadyRead()
{
    m_buffer.append(m_socket.readAll());
    processBuffer();
}

void Connection::onDisconnected()
{
    m_attached = false;
    Q_EMIT disconnected();
}

void Connection::onErrorOccurred(QLocalSocket::LocalSocketError error)
{
    Q_UNUSED(error)
    if (!m_attached) {
        fail(m_socket.errorString());
    } else {
        Q_EMIT errorOccurred(m_socket.errorString());
    }
}

void Connection::processBuffer()
{
    while (!m_buffer.isEmpty()) {
        const Proto::DecodeResult decoded = Proto::decode(m_buffer);
        if (decoded.error == Proto::DecodeError::NeedMoreData) {
            break;
        }
        if (decoded.error != Proto::DecodeError::None || !decoded.frame.has_value()) {
            fail(QStringLiteral("protocol framing error: %1").arg(QString::fromLatin1(Proto::toString(decoded.error))));
            return;
        }

        m_buffer.remove(0, decoded.consumed);
        const Proto::Frame &frame = *decoded.frame;
        if (frame.type == Proto::FrameType::Json) {
            handleJson(frame.payload);
        } else {
            handleBinary(frame.type, frame.payload);
        }
    }
}

void Connection::handleJson(const QByteArray &payload)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        fail(QStringLiteral("invalid JSON from daemon"));
        return;
    }

    const QJsonObject object = document.object();
    if (object.contains(QStringLiteral("id"))) {
        const qint64 id = object.value(QStringLiteral("id")).toInteger();
        if (!object.value(QStringLiteral("ok")).toBool()) {
            const QJsonObject error = object.value(QStringLiteral("error")).toObject();
            const QString message = error.value(QStringLiteral("message")).toString();
            fail(message.isEmpty() ? QStringLiteral("daemon rejected a request") : message);
            return;
        }

        if (id == m_helloRequestId) {
            m_helloDone = true;
            requestAttach();
        } else if (id == m_attachRequestId) {
            m_connectionId = object.value(QStringLiteral("result")).toObject().value(QStringLiteral("connection_id")).toString();
        }
        return;
    }

    const QString event = object.value(QStringLiteral("event")).toString();
    const QJsonObject data = object.value(QStringLiteral("data")).toObject();

    if (event == QStringLiteral("workspace_state")) {
        const QJsonArray panes = data.value(QStringLiteral("panes")).toArray();
        if (!panes.isEmpty()) {
            const QJsonObject pane = panes.at(0).toObject();
            m_paneId = static_cast<quint32>(pane.value(QStringLiteral("id")).toInt());
            m_historyLimit = pane.value(QStringLiteral("history_limit")).toInt(10000);
            const QJsonObject size = pane.value(QStringLiteral("size")).toObject();
            m_size = QSize(size.value(QStringLiteral("cols")).toInt(80), size.value(QStringLiteral("rows")).toInt(24));
        }
    } else if (event == QStringLiteral("snapshot_begin")) {
        const int columns = data.value(QStringLiteral("cols")).toInt(m_size.width());
        const int rows = data.value(QStringLiteral("rows")).toInt(m_size.height());
        QString error;
        if (!m_model.reset(columns, rows, m_historyLimit, &error)) {
            Q_EMIT errorOccurred(error);
            return;
        }
        m_size = QSize(columns, rows);
    } else if (event == QStringLiteral("snapshot_end")) {
        // Snapshot chunks have already been fed to the model.
    } else if (event == QStringLiteral("ready")) {
        m_attached = true;
        Q_EMIT attached();
    } else if (event == QStringLiteral("pane_resized")) {
        const QJsonObject size = data.value(QStringLiteral("size")).toObject();
        const QSize newSize(size.value(QStringLiteral("cols")).toInt(), size.value(QStringLiteral("rows")).toInt());
        if (newSize.isValid()) {
            m_size = newSize;
            m_model.setSize(newSize.width(), newSize.height());
            Q_EMIT terminalResized(newSize);
        }
    } else if (event == QStringLiteral("input_rejected")) {
        Q_EMIT errorOccurred(QStringLiteral("daemon rejected input: %1").arg(data.value(QStringLiteral("reason")).toString()));
    } else if (event == QStringLiteral("server_shutdown")) {
        Q_EMIT disconnected();
    } else if (event == QStringLiteral("error")) {
        Q_EMIT errorOccurred(data.value(QStringLiteral("message")).toString());
    }
}

void Connection::handleBinary(Proto::FrameType type, const QByteArray &payload)
{
    if (type != Proto::FrameType::Data && type != Proto::FrameType::Snapshot) {
        return;
    }

    const auto paneId = Proto::readPaneId(payload);
    if (!paneId.has_value() || *paneId != m_paneId) {
        return;
    }

    m_model.receive(payload.mid(4));
}

void Connection::sendJson(const QJsonObject &object)
{
    sendFrame(Proto::FrameType::Json, Proto::encodeJson(object));
}

void Connection::sendFrame(Proto::FrameType type, QByteArrayView payload)
{
    if (m_socket.state() != QLocalSocket::ConnectedState) {
        return;
    }
    const auto frame = Proto::encode(type, payload);
    if (!frame.has_value()) {
        Q_EMIT errorOccurred(QStringLiteral("failed to encode protocol frame"));
        return;
    }
    m_socket.write(*frame);
    m_socket.flush();
}

void Connection::requestAttach()
{
    if (m_attachRequested) {
        return;
    }
    m_attachRequested = true;

    QJsonObject size;
    size.insert(QStringLiteral("cols"), m_size.width());
    size.insert(QStringLiteral("rows"), m_size.height());

    QJsonObject params;
    params.insert(QStringLiteral("workspace"), QStringLiteral("main"));
    params.insert(QStringLiteral("role"), QStringLiteral("control"));
    params.insert(QStringLiteral("size"), size);

    QJsonObject request;
    m_attachRequestId = m_nextRequestId++;
    request.insert(QStringLiteral("id"), m_attachRequestId);
    request.insert(QStringLiteral("op"), QStringLiteral("attach"));
    request.insert(QStringLiteral("params"), params);
    sendJson(request);
}

void Connection::fail(const QString &message)
{
    m_attached = false;
    Q_EMIT connectionFailed(message);
    m_socket.disconnectFromServer();
}
} // namespace Qqk::Client
