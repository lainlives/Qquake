// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "client/connection.h"

#include "core/terminalmodel.h"
#include "proto/messages.h"
#include "proto/version.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QUuid>

#include <utility>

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

Qqk::Core::TerminalModel *Connection::model(quint32 paneId) const
{
    return m_models.value(paneId, nullptr);
}

QJsonObject Connection::workspaceJson() const
{
    return m_workspaceObject;
}

QJsonArray Connection::panesJson() const
{
    return m_panesArray;
}

QString Connection::socketPath() const
{
    return m_socketPath;
}

bool Connection::isAttached() const
{
    return m_attached;
}

void Connection::sendInput(quint32 paneId, const QByteArray &data)
{
    if (!m_attached || paneId == 0 || data.isEmpty()) {
        return;
    }
    sendFrame(Proto::FrameType::Input, Proto::panePayload(paneId, data));
}

void Connection::sendResize(const QSize &size)
{
    if (!m_attached) {
        return;
    }

    m_size = size;

    QJsonObject params;
    params.insert(QStringLiteral("size"), QJsonObject {{QStringLiteral("cols"), size.width()}, {QStringLiteral("rows"), size.height()}});
    sendRequest(QStringLiteral("resize"), params);
}

void Connection::requestSize(const QSize &size)
{
    m_size = size;
    if (m_attached) {
        sendResize(size);
    }
}

void Connection::requestNewTab(const QString &profile)
{
    QJsonObject params;
    params.insert(QStringLiteral("activate"), true);
    if (!profile.isEmpty()) {
        params.insert(QStringLiteral("profile"), profile);
    }
    sendRequest(QStringLiteral("new_tab"), params);
}

void Connection::requestListProfiles()
{
    m_profilesRequestId = m_nextRequestId++;
    sendJson(QJsonObject {{QStringLiteral("id"), m_profilesRequestId},
                          {QStringLiteral("op"), QStringLiteral("list_profiles")},
                          {QStringLiteral("params"), QJsonObject()}});
}

void Connection::requestCloseTab(const QString &tabId)
{
    sendRequest(QStringLiteral("close_tab"), QJsonObject {{QStringLiteral("tab"), tabId}});
}

void Connection::requestRenameTab(const QString &tabId, const QString &title)
{
    sendRequest(QStringLiteral("rename_tab"), QJsonObject {{QStringLiteral("tab"), tabId}, {QStringLiteral("title"), title}});
}

void Connection::requestMoveTab(const QString &tabId, int index)
{
    sendRequest(QStringLiteral("move_tab"), QJsonObject {{QStringLiteral("tab"), tabId}, {QStringLiteral("index"), index}});
}

void Connection::requestActivateTab(const QString &tabId)
{
    sendRequest(QStringLiteral("activate_tab"), QJsonObject {{QStringLiteral("tab"), tabId}});
}

void Connection::requestFocusPane(quint32 paneId)
{
    sendRequest(QStringLiteral("focus_pane"), QJsonObject {{QStringLiteral("pane"), static_cast<int>(paneId)}});
}

void Connection::requestNewPane(const QString &tabId, quint32 targetPaneId, Qt::Orientation orientation, double ratio)
{
    QJsonObject params;
    params.insert(QStringLiteral("tab"), tabId);
    params.insert(QStringLiteral("target"), static_cast<int>(targetPaneId));
    params.insert(QStringLiteral("split"), orientation == Qt::Vertical ? QStringLiteral("column") : QStringLiteral("row"));
    params.insert(QStringLiteral("ratio"), ratio);
    sendRequest(QStringLiteral("new_pane"), params);
}

void Connection::requestClosePane(quint32 paneId)
{
    sendRequest(QStringLiteral("close_pane"), QJsonObject {{QStringLiteral("pane"), static_cast<int>(paneId)}});
}

void Connection::requestResizeSplit(const QString &nodeId, double ratio)
{
    sendRequest(QStringLiteral("resize_split"), QJsonObject {{QStringLiteral("node"), nodeId}, {QStringLiteral("ratio"), ratio}});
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

    m_helloRequestId = m_nextRequestId++;
    sendJson(QJsonObject {
        {QStringLiteral("id"), m_helloRequestId}, {QStringLiteral("op"), QStringLiteral("hello")}, {QStringLiteral("params"), params}});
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
        } else if (id == m_profilesRequestId) {
            QStringList names;
            for (const QJsonValue &profileValue :
                 object.value(QStringLiteral("result")).toObject().value(QStringLiteral("profiles")).toArray()) {
                const QString name = profileValue.toObject().value(QStringLiteral("name")).toString();
                if (!name.isEmpty()) {
                    names.append(name);
                }
            }
            Q_EMIT profilesAvailable(names);
        }
        return;
    }

    const QString event = object.value(QStringLiteral("event")).toString();
    const QJsonObject data = object.value(QStringLiteral("data")).toObject();

    if (event == QStringLiteral("workspace_state")) {
        syncWorkspace(data.value(QStringLiteral("workspace")).toObject(), data.value(QStringLiteral("panes")).toArray());
    } else if (event == QStringLiteral("snapshot_begin")) {
        const quint32 paneId = static_cast<quint32>(data.value(QStringLiteral("pane")).toInt());
        const int columns = data.value(QStringLiteral("cols")).toInt(m_size.width());
        const int rows = data.value(QStringLiteral("rows")).toInt(m_size.height());
        int historyLimit = 10000;
        for (const QJsonValue &paneValue : std::as_const(m_panesArray)) {
            const QJsonObject pane = paneValue.toObject();
            if (static_cast<quint32>(pane.value(QStringLiteral("id")).toInt()) == paneId) {
                historyLimit = pane.value(QStringLiteral("history_limit")).toInt(10000);
                break;
            }
        }
        ensureModel(paneId, QSize(columns, rows), historyLimit);
        m_models.value(paneId)->reset(columns, rows, historyLimit);
    } else if (event == QStringLiteral("snapshot_end")) {
        // Snapshot chunks have already been fed to the model.
    } else if (event == QStringLiteral("ready")) {
        m_attached = true;
        Q_EMIT attached();
        requestListProfiles();
    } else if (event == QStringLiteral("pane_resized")) {
        const quint32 paneId = static_cast<quint32>(data.value(QStringLiteral("pane")).toInt());
        const QJsonObject size = data.value(QStringLiteral("size")).toObject();
        const QSize newSize(size.value(QStringLiteral("cols")).toInt(), size.value(QStringLiteral("rows")).toInt());
        if (Qqk::Core::TerminalModel *paneModel = model(paneId); paneModel && newSize.isValid()) {
            paneModel->setSize(newSize.width(), newSize.height());
            Q_EMIT paneResized(paneId, newSize);
        }
    } else if (event == QStringLiteral("active_changed")) {
        m_activeTab = data.value(QStringLiteral("tab")).toString();
        m_activePane = static_cast<quint32>(data.value(QStringLiteral("pane")).toInt());
        Q_EMIT activeChanged(m_activeTab, m_activePane);
    } else if (event == QStringLiteral("input_rejected")) {
        Q_EMIT errorOccurred(QStringLiteral("daemon rejected input: %1").arg(data.value(QStringLiteral("reason")).toString()));
    } else if (event == QStringLiteral("server_shutdown")) {
        Q_EMIT disconnected();
    }
}

void Connection::handleBinary(Proto::FrameType type, const QByteArray &payload)
{
    if (type != Proto::FrameType::Data && type != Proto::FrameType::Snapshot) {
        return;
    }

    const auto paneId = Proto::readPaneId(payload);
    if (!paneId.has_value()) {
        return;
    }

    if (Qqk::Core::TerminalModel *paneModel = model(*paneId)) {
        paneModel->receive(payload.mid(4));
    }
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

void Connection::sendRequest(const QString &operation, const QJsonObject &params)
{
    QJsonObject request;
    request.insert(QStringLiteral("id"), m_nextRequestId++);
    request.insert(QStringLiteral("op"), operation);
    request.insert(QStringLiteral("params"), params);
    sendJson(request);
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

    m_attachRequestId = m_nextRequestId++;
    sendJson(QJsonObject {{QStringLiteral("id"), m_attachRequestId},
                          {QStringLiteral("op"), QStringLiteral("attach")},
                          {QStringLiteral("params"),
                           QJsonObject {{QStringLiteral("workspace"), QStringLiteral("main")},
                                        {QStringLiteral("role"), QStringLiteral("control")},
                                        {QStringLiteral("size"), size}}}});
}

void Connection::syncWorkspace(const QJsonObject &workspace, const QJsonArray &panes)
{
    m_workspaceObject = workspace;
    m_panesArray = panes;

    QSet<quint32> livePanes;
    for (const QJsonValue &paneValue : panes) {
        const QJsonObject pane = paneValue.toObject();
        const quint32 paneId = static_cast<quint32>(pane.value(QStringLiteral("id")).toInt());
        if (paneId == 0) {
            continue;
        }
        livePanes.insert(paneId);
        const QJsonObject size = pane.value(QStringLiteral("size")).toObject();
        ensureModel(paneId,
                    QSize(size.value(QStringLiteral("cols")).toInt(80), size.value(QStringLiteral("rows")).toInt(24)),
                    pane.value(QStringLiteral("history_limit")).toInt(10000));
    }

    const QList<quint32> existing = m_models.keys();
    for (quint32 paneId : existing) {
        if (!livePanes.contains(paneId)) {
            Qqk::Core::TerminalModel *paneModel = m_models.take(paneId);
            paneModel->deleteLater();
        }
    }

    m_activeTab = workspace.value(QStringLiteral("active_tab")).toString();
    m_activePane = 0;
    for (const QJsonValue &tabValue : workspace.value(QStringLiteral("tabs")).toArray()) {
        const QJsonObject tab = tabValue.toObject();
        if (tab.value(QStringLiteral("id")).toString() == m_activeTab) {
            m_activePane = static_cast<quint32>(tab.value(QStringLiteral("active_pane")).toInt());
            break;
        }
    }

    Q_EMIT workspaceChanged(m_workspaceObject, m_panesArray);
}

void Connection::ensureModel(quint32 paneId, const QSize &size, int historyLimit)
{
    auto *paneModel = m_models.value(paneId, nullptr);
    if (!paneModel) {
        paneModel = new Qqk::Core::TerminalModel(this);
        QString error;
        paneModel->reset(size.width(), size.height(), historyLimit, &error);
        m_models.insert(paneId, paneModel);
    }
}

void Connection::fail(const QString &message)
{
    m_attached = false;
    Q_EMIT connectionFailed(message);
    m_socket.disconnectFromServer();
}
} // namespace Qqk::Client
