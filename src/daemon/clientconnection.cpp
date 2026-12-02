// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "daemon/clientconnection.h"

#include "core/profiles.h"
#include "core/sessionprofile.h"
#include "core/workspace.h"
#include "daemon/logging.h"
#include "proto/messages.h"
#include "proto/version.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSet>
#include <QSysInfo>
#include <QUuid>

#include <algorithm>

namespace Qqk::Daemon
{
namespace
{
constexpr qsizetype MaxBufferedBytes = static_cast<qsizetype>(Proto::MaxFrameLength) + 1024 * 1024;
constexpr qsizetype MaxOutgoingBytes = 8 * 1024 * 1024;
constexpr qsizetype SnapshotChunkSize = 256 * 1024;
} // namespace

ClientConnection::ClientConnection(QLocalSocket *socket, Qqk::Core::Workspace *workspace, QObject *parent)
    : QObject(parent), m_socket(socket), m_workspace(workspace)
{
    m_socket->setParent(this);
}

ClientConnection::~ClientConnection() = default;

void ClientConnection::start()
{
    connect(m_socket, &QLocalSocket::readyRead, this, &ClientConnection::onReadyRead);
    connect(m_socket, &QLocalSocket::disconnected, this, &ClientConnection::onDisconnected);
    connect(m_socket, &QLocalSocket::errorOccurred, this, &ClientConnection::onErrorOccurred);

    if (m_socket->state() != QLocalSocket::ConnectedState) {
        close();
        return;
    }

    if (m_socket->bytesAvailable() > 0) {
        onReadyRead();
    }
}

void ClientConnection::close()
{
    if (m_closed) {
        return;
    }
    m_closed = true;

    if (m_socket) {
        m_socket->flush();
        m_socket->disconnect(this);
        m_socket->disconnectFromServer();
        m_socket->close();
        m_socket->deleteLater();
        m_socket = nullptr;
    }

    Q_EMIT closed(this);
    deleteLater();
}

bool ClientConnection::isAttached() const
{
    return m_attached;
}

QString ClientConnection::connectionId() const
{
    return m_connectionId;
}

void ClientConnection::sendEvent(const QString &event, const QJsonObject &data)
{
    sendJson(Proto::makeEvent(event, data));
}

void ClientConnection::sendData(quint32 paneId, const QByteArray &data)
{
    sendFrame(Proto::FrameType::Data, Proto::panePayload(paneId, data));
}

void ClientConnection::onReadyRead()
{
    if (m_closed || !m_socket) {
        return;
    }

    m_buffer.append(m_socket->readAll());
    processBuffer();
}

void ClientConnection::onDisconnected()
{
    close();
}

void ClientConnection::onErrorOccurred(QLocalSocket::LocalSocketError error)
{
    if (m_closed || !m_socket) {
        close();
        return;
    }
    if (error != QLocalSocket::PeerClosedError) {
        qCWarning(lcDaemon) << "client socket error:" << m_socket->errorString();
    }
    close();
}

void ClientConnection::processBuffer()
{
    while (!m_closed && !m_buffer.isEmpty()) {
        const Proto::DecodeResult result = Proto::decode(m_buffer);
        if (result.error == Proto::DecodeError::NeedMoreData) {
            break;
        }
        if (result.error != Proto::DecodeError::None) {
            sendError(0, QStringLiteral("bad_frame"), QString::fromLatin1(Proto::toString(result.error)), true);
            close();
            return;
        }
        if (!result.frame.has_value() || result.consumed <= 0) {
            sendError(0, QStringLiteral("bad_frame"), QStringLiteral("empty decoded frame"), true);
            close();
            return;
        }

        m_buffer.remove(0, result.consumed);
        const Proto::Frame &frame = *result.frame;

        switch (frame.type) {
        case Proto::FrameType::Json:
            handleJson(frame.payload);
            break;
        case Proto::FrameType::Input:
            handleInput(frame.payload);
            break;
        case Proto::FrameType::Data:
        case Proto::FrameType::Snapshot:
            sendError(0, QStringLiteral("bad_frame"), QStringLiteral("client sent a server-only frame type"), true);
            close();
            return;
        }
    }

    if (!m_closed && m_buffer.size() > MaxBufferedBytes) {
        sendError(0, QStringLiteral("bad_frame"), QStringLiteral("input buffer limit exceeded"), true);
        close();
    }
}

void ClientConnection::handleJson(const QByteArray &payload)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        sendError(0, QStringLiteral("bad_json"), parseError.errorString(), true);
        close();
        return;
    }

    const QJsonObject object = document.object();
    const QJsonValue idValue = object.value(QStringLiteral("id"));
    if (!idValue.isDouble() || idValue.toInteger() <= 0) {
        sendError(0, QStringLiteral("bad_request"), QStringLiteral("request id must be a positive integer"), true);
        close();
        return;
    }

    const qint64 id = idValue.toInteger();
    const QString operation = object.value(QStringLiteral("op")).toString();
    if (operation.isEmpty()) {
        sendError(id, QStringLiteral("bad_request"), QStringLiteral("missing op"), false);
        return;
    }

    if (object.contains(QStringLiteral("params")) && !object.value(QStringLiteral("params")).isObject()) {
        sendError(id, QStringLiteral("bad_request"), QStringLiteral("params must be an object"), false);
        return;
    }

    handleRequest(id, operation, object.value(QStringLiteral("params")).toObject());
}

void ClientConnection::handleRequest(qint64 id, const QString &operation, const QJsonObject &params)
{
    if (operation == QStringLiteral("hello")) {
        if (m_helloDone) {
            sendError(id, QStringLiteral("bad_request"), QStringLiteral("hello already received"), true);
            close();
            return;
        }

        const QJsonObject proto = params.value(QStringLiteral("proto")).toObject();
        if (proto.value(QStringLiteral("major")).toInt(-1) != Proto::ProtocolMajor) {
            sendError(id,
                      QStringLiteral("protocol_mismatch"),
                      QStringLiteral("unsupported protocol major (server speaks %1)").arg(Proto::ProtocolMajor),
                      true);
            close();
            return;
        }

        bool hasSnapshotCapability = false;
        const QJsonArray capabilities = params.value(QStringLiteral("capabilities")).toArray();
        for (const QJsonValue &capability : capabilities) {
            if (capability.toString() == QStringLiteral("ansi-snapshot")) {
                hasSnapshotCapability = true;
                break;
            }
        }
        if (!hasSnapshotCapability) {
            sendError(id, QStringLiteral("unsupported_capability"), QStringLiteral("ansi-snapshot is required"), true);
            close();
            return;
        }

        m_helloDone = true;

        QJsonObject server;
        server.insert(QStringLiteral("version"), QCoreApplication::applicationVersion());
        server.insert(QStringLiteral("hostname"), QSysInfo::machineHostName());
        server.insert(QStringLiteral("pid"), static_cast<qint64>(QCoreApplication::applicationPid()));

        QJsonObject workspace;
        workspace.insert(QStringLiteral("id"), QStringLiteral("main"));
        workspace.insert(QStringLiteral("name"), QStringLiteral("main"));
        workspace.insert(QStringLiteral("revision"), static_cast<qint64>(m_workspace->revision()));

        QJsonObject result;
        result.insert(QStringLiteral("proto"),
                      QJsonObject {{QStringLiteral("major"), Proto::ProtocolMajor}, {QStringLiteral("minor"), Proto::ProtocolMinor}});
        result.insert(QStringLiteral("server"), server);
        result.insert(QStringLiteral("capabilities"), Proto::serverCapabilities());
        result.insert(QStringLiteral("limits"), Proto::serverLimits());
        result.insert(QStringLiteral("workspaces"), QJsonArray {workspace});
        sendResponse(id, result);
        return;
    }

    if (operation == QStringLiteral("attach")) {
        if (!m_helloDone) {
            sendError(id, QStringLiteral("not_attached"), QStringLiteral("hello must precede attach"), false);
            return;
        }
        if (m_attached) {
            sendError(id, QStringLiteral("already_attached"), QStringLiteral("connection is already attached"), false);
            return;
        }

        const QString workspaceId = params.value(QStringLiteral("workspace")).toString(QStringLiteral("main"));
        if (workspaceId != QStringLiteral("main")) {
            sendError(id, QStringLiteral("unknown_workspace"), QStringLiteral("unknown workspace: %1").arg(workspaceId), false);
            return;
        }

        const QString role = params.value(QStringLiteral("role")).toString(QStringLiteral("control"));
        if (role != QStringLiteral("control") && role != QStringLiteral("view")) {
            sendError(id, QStringLiteral("bad_request"), QStringLiteral("role must be control or view"), false);
            return;
        }

        const QJsonObject sizeObject = params.value(QStringLiteral("size")).toObject();
        const int columns = sizeObject.value(QStringLiteral("cols")).toInt();
        const int rows = sizeObject.value(QStringLiteral("rows")).toInt();
        if (columns < 2 || columns > 1000 || rows < 2 || rows > 1000) {
            sendError(id, QStringLiteral("bad_request"), QStringLiteral("size must be within 2..1000 columns and rows"), false);
            return;
        }

        m_role = role;
        m_size = QSize(columns, rows);
        m_connectionId = QUuid::createUuid().toString(QUuid::WithoutBraces);

        if (m_role == QStringLiteral("control")) {
            m_workspace->resize(m_size);
        }

        m_attached = true;

        QJsonObject result;
        result.insert(QStringLiteral("connection_id"), m_connectionId);
        result.insert(QStringLiteral("workspace"), QStringLiteral("main"));
        result.insert(QStringLiteral("role"), m_role);
        sendResponse(id, result);

        sendEvent(QStringLiteral("workspace_state"), m_workspace->stateJson());
        const QList<quint32> paneIds = m_workspace->paneIds();
        for (quint32 paneId : paneIds) {
            sendSnapshot(paneId);
        }

        QJsonObject ready;
        ready.insert(QStringLiteral("workspace"), QStringLiteral("main"));
        ready.insert(QStringLiteral("connection_id"), m_connectionId);
        sendEvent(QStringLiteral("ready"), ready);
        return;
    }

    if (operation == QStringLiteral("detach")) {
        sendResponse(id, {});
        close();
        return;
    }

    if (operation == QStringLiteral("ping")) {
        QJsonObject result;
        result.insert(QStringLiteral("t"), params.value(QStringLiteral("t")));
        result.insert(QStringLiteral("server_time"), static_cast<qint64>(QDateTime::currentMSecsSinceEpoch()));
        sendResponse(id, result);
        return;
    }

    if (!m_attached) {
        sendError(id, QStringLiteral("not_attached"), QStringLiteral("operation requires an attached connection"), false);
        return;
    }

    if (operation == QStringLiteral("resize")) {
        const QJsonObject sizeObject = params.value(QStringLiteral("size")).toObject();
        const int columns = sizeObject.value(QStringLiteral("cols")).toInt();
        const int rows = sizeObject.value(QStringLiteral("rows")).toInt();
        if (columns < 2 || columns > 1000 || rows < 2 || rows > 1000) {
            sendError(id, QStringLiteral("bad_request"), QStringLiteral("size must be within 2..1000 columns and rows"), false);
            return;
        }

        const QSize requested(columns, rows);
        if (m_role == QStringLiteral("view")) {
            QJsonObject result;
            result.insert(QStringLiteral("applied"), false);
            result.insert(QStringLiteral("size"),
                          QJsonObject {{QStringLiteral("cols"), m_workspace->size().width()},
                                       {QStringLiteral("rows"), m_workspace->size().height()}});
            result.insert(QStringLiteral("revision"), static_cast<qint64>(m_workspace->revision()));
            sendResponse(id, result);
            return;
        }

        m_workspace->resize(requested);
        QJsonObject result;
        result.insert(QStringLiteral("applied"), true);
        result.insert(
            QStringLiteral("size"),
            QJsonObject {{QStringLiteral("cols"), m_workspace->size().width()}, {QStringLiteral("rows"), m_workspace->size().height()}});
        result.insert(QStringLiteral("revision"), static_cast<qint64>(m_workspace->revision()));
        sendResponse(id, result);
        return;
    }

    if (operation == QStringLiteral("get_state")) {
        sendResponse(id, m_workspace->stateJson());
        return;
    }

    if (operation == QStringLiteral("list_profiles")) {
        QJsonArray profiles;
        for (const QString &name : Qqk::Core::profileNames()) {
            Qqk::Core::SessionProfile profile;
            if (!Qqk::Core::loadProfile(name, &profile)) {
                continue;
            }
            QJsonObject profileObject;
            profileObject.insert(QStringLiteral("name"), name);
            profileObject.insert(QStringLiteral("program"), profile.program);
            profileObject.insert(QStringLiteral("args"), QJsonArray::fromStringList(profile.arguments));
            profileObject.insert(QStringLiteral("cwd"), profile.workingDirectory);
            profileObject.insert(QStringLiteral("term"), QStringLiteral("xterm-256color"));
            profiles.append(profileObject);
        }

        QJsonObject result;
        result.insert(QStringLiteral("profiles"), profiles);
        sendResponse(id, result);
        return;
    }

    if (operation == QStringLiteral("new_tab")) {
        const QString profileName = params.value(QStringLiteral("profile")).toString();
        Qqk::Core::SessionProfile profile;
        QString profileError;
        if (!Qqk::Core::loadProfile(profileName, &profile, &profileError)) {
            sendError(id, QStringLiteral("unknown_profile"), profileError, false);
            return;
        }
        const QString cwd = params.value(QStringLiteral("cwd")).toString();
        if (!cwd.isEmpty()) {
            profile.workingDirectory = cwd;
        }
        const QString title = params.value(QStringLiteral("title")).toString();
        const bool activate = params.value(QStringLiteral("activate")).toBool(true);

        QString error;
        const auto tab = m_workspace->newTab(profile, title, activate, &error);
        if (tab.paneId == 0) {
            sendError(id, QStringLiteral("bad_request"), error, false);
            return;
        }

        QJsonObject result;
        result.insert(QStringLiteral("tab"), tab.tabId);
        result.insert(QStringLiteral("pane"), static_cast<int>(tab.paneId));
        result.insert(QStringLiteral("revision"), static_cast<qint64>(tab.revision));
        sendResponse(id, result);
        return;
    }

    if (operation == QStringLiteral("close_tab")) {
        QString error;
        const QString tab = params.value(QStringLiteral("tab")).toString();
        if (tab.isEmpty() || !m_workspace->closeTab(tab, &error)) {
            sendError(id, QStringLiteral("bad_request"), error.isEmpty() ? QStringLiteral("missing tab") : error, false);
            return;
        }
        sendResponse(id, QJsonObject {{QStringLiteral("revision"), static_cast<qint64>(m_workspace->revision())}});
        return;
    }

    if (operation == QStringLiteral("rename_tab")) {
        QString error;
        const QString tab = params.value(QStringLiteral("tab")).toString();
        const QString title = params.value(QStringLiteral("title")).toString();
        if (tab.isEmpty() || !m_workspace->renameTab(tab, title, &error)) {
            sendError(id, QStringLiteral("bad_request"), error.isEmpty() ? QStringLiteral("missing tab") : error, false);
            return;
        }
        sendResponse(id, QJsonObject {{QStringLiteral("revision"), static_cast<qint64>(m_workspace->revision())}});
        return;
    }

    if (operation == QStringLiteral("move_tab")) {
        QString error;
        const QString tab = params.value(QStringLiteral("tab")).toString();
        const int index = params.value(QStringLiteral("index")).toInt();
        if (tab.isEmpty() || !m_workspace->moveTab(tab, index, &error)) {
            sendError(id, QStringLiteral("bad_request"), error.isEmpty() ? QStringLiteral("missing tab") : error, false);
            return;
        }
        sendResponse(id, QJsonObject {{QStringLiteral("revision"), static_cast<qint64>(m_workspace->revision())}});
        return;
    }

    if (operation == QStringLiteral("activate_tab")) {
        QString error;
        const QString tab = params.value(QStringLiteral("tab")).toString();
        if (tab.isEmpty() || !m_workspace->activateTab(tab, &error)) {
            sendError(id, QStringLiteral("bad_request"), error.isEmpty() ? QStringLiteral("missing tab") : error, false);
            return;
        }
        sendResponse(id, QJsonObject {{QStringLiteral("revision"), static_cast<qint64>(m_workspace->revision())}});
        return;
    }

    if (operation == QStringLiteral("focus_pane")) {
        QString error;
        const quint32 pane = static_cast<quint32>(params.value(QStringLiteral("pane")).toInt());
        if (pane == 0 || !m_workspace->focusPane(pane, &error)) {
            sendError(id, QStringLiteral("bad_request"), error.isEmpty() ? QStringLiteral("missing pane") : error, false);
            return;
        }
        sendResponse(id, QJsonObject {{QStringLiteral("revision"), static_cast<qint64>(m_workspace->revision())}});
        return;
    }

    if (operation == QStringLiteral("new_pane")) {
        const QString tab = params.value(QStringLiteral("tab")).toString();
        const quint32 target = static_cast<quint32>(params.value(QStringLiteral("target")).toInt());
        const QString split = params.value(QStringLiteral("split")).toString(QStringLiteral("row"));
        const Qt::Orientation orientation = split == QStringLiteral("column") ? Qt::Vertical : Qt::Horizontal;
        const double ratio = params.value(QStringLiteral("ratio")).toDouble(0.5);

        Qqk::Core::SessionProfile profile = Qqk::Core::defaultSessionProfile();
        const QString cwd = params.value(QStringLiteral("cwd")).toString();
        if (!cwd.isEmpty()) {
            profile.workingDirectory = cwd;
        }

        QString error;
        const auto pane = m_workspace->newPane(tab, target, orientation, ratio, profile, &error);
        if (pane.paneId == 0) {
            sendError(id, QStringLiteral("bad_request"), error, false);
            return;
        }

        QJsonObject result;
        result.insert(QStringLiteral("pane"), static_cast<int>(pane.paneId));
        result.insert(QStringLiteral("node"), pane.nodeId);
        result.insert(QStringLiteral("revision"), static_cast<qint64>(pane.revision));
        sendResponse(id, result);
        return;
    }

    if (operation == QStringLiteral("close_pane")) {
        const quint32 pane = static_cast<quint32>(params.value(QStringLiteral("pane")).toInt());
        QString error;
        if (pane == 0 || !m_workspace->closePane(pane, &error)) {
            sendError(id, QStringLiteral("bad_request"), error.isEmpty() ? QStringLiteral("missing pane") : error, false);
            return;
        }
        sendResponse(id, QJsonObject {{QStringLiteral("revision"), static_cast<qint64>(m_workspace->revision())}});
        return;
    }

    if (operation == QStringLiteral("resize_split")) {
        const QString node = params.value(QStringLiteral("node")).toString();
        const double ratio = params.value(QStringLiteral("ratio")).toDouble(0.5);
        QString error;
        if (node.isEmpty() || !m_workspace->resizeSplit(node, ratio, &error)) {
            sendError(id, QStringLiteral("bad_request"), error.isEmpty() ? QStringLiteral("missing node") : error, false);
            return;
        }
        sendResponse(id, QJsonObject {{QStringLiteral("revision"), static_cast<qint64>(m_workspace->revision())}});
        return;
    }

    sendError(id, QStringLiteral("unknown_op"), QStringLiteral("unknown operation: %1").arg(operation), false);
}

void ClientConnection::handleInput(QByteArrayView payload)
{
    if (!m_attached || m_role != QStringLiteral("control")) {
        sendEvent(QStringLiteral("input_rejected"), QJsonObject {{QStringLiteral("reason"), QStringLiteral("view_only")}});
        return;
    }

    const auto paneId = Proto::readPaneId(payload);
    if (!paneId.has_value()) {
        sendError(0, QStringLiteral("bad_frame"), QStringLiteral("input frame is missing a pane id"), true);
        close();
        return;
    }

    if (!m_workspace->write(*paneId, payload.sliced(4).toByteArray())) {
        rejectInput(*paneId, QStringLiteral("pane_closed"));
    }
}

void ClientConnection::sendJson(const QJsonObject &object)
{
    sendFrame(Proto::FrameType::Json, Proto::encodeJson(object));
}

void ClientConnection::sendFrame(Proto::FrameType type, QByteArrayView payload)
{
    if (m_closed || !m_socket) {
        return;
    }
    if (m_socket->state() != QLocalSocket::ConnectedState) {
        close();
        return;
    }
    if (m_socket->bytesToWrite() > MaxOutgoingBytes) {
        qCWarning(lcDaemon) << "client output backlog exceeded; closing connection";
        close();
        return;
    }

    const auto frame = Proto::encode(type, payload);
    if (!frame.has_value()) {
        qCWarning(lcDaemon) << "failed to encode outgoing frame";
        close();
        return;
    }
    m_socket->write(*frame);
}

void ClientConnection::sendResponse(qint64 id, const QJsonObject &result)
{
    sendJson(Proto::makeResponse(id, result));
}

void ClientConnection::sendError(qint64 id, const QString &code, const QString &message, bool fatal, const QJsonObject &data)
{
    sendJson(Proto::makeError(id, code, message, fatal, data));
}

void ClientConnection::sendSnapshot(quint32 paneId)
{
    const QByteArray snapshot = m_workspace->snapshot(paneId);
    const QSize size = m_workspace->paneSize(paneId);
    if (!size.isValid()) {
        return;
    }

    QJsonObject begin;
    begin.insert(QStringLiteral("pane"), static_cast<int>(paneId));
    begin.insert(QStringLiteral("cols"), size.width());
    begin.insert(QStringLiteral("rows"), size.height());
    begin.insert(QStringLiteral("history_lines"), snapshot.count('\n'));
    begin.insert(QStringLiteral("screen_lines"), size.height());
    begin.insert(QStringLiteral("alternate"), false);
    begin.insert(QStringLiteral("encoding"), QStringLiteral("UTF-8"));
    begin.insert(QStringLiteral("revision"), static_cast<qint64>(m_workspace->revision()));
    sendEvent(QStringLiteral("snapshot_begin"), begin);

    for (qsizetype offset = 0; offset < snapshot.size(); offset += SnapshotChunkSize) {
        const qsizetype chunkSize = std::min(SnapshotChunkSize, snapshot.size() - offset);
        sendFrame(Proto::FrameType::Snapshot, Proto::panePayload(paneId, snapshot.sliced(offset, chunkSize)));
    }

    sendEvent(QStringLiteral("snapshot_end"), QJsonObject {{QStringLiteral("pane"), static_cast<int>(paneId)}});
}

void ClientConnection::rejectInput(quint32 paneId, const QString &reason)
{
    QJsonObject data;
    data.insert(QStringLiteral("pane"), static_cast<int>(paneId));
    data.insert(QStringLiteral("reason"), reason);
    sendEvent(QStringLiteral("input_rejected"), data);
}
} // namespace Qqk::Daemon
