// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "daemon/daemon.h"

#include "core/paths.h"
#include "core/sessionprofile.h"
#include "core/workspace.h"
#include "daemon/clientconnection.h"
#include "daemon/logging.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QLockFile>
#include <QLocalSocket>
#include <QSocketNotifier>

#include <csignal>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <utility>

namespace Qqk::Daemon
{
namespace
{
int g_signalWriteFd = -1;

void handleTerminationSignal(int)
{
    if (g_signalWriteFd >= 0) {
        const char byte = 1;
        const ssize_t written = ::write(g_signalWriteFd, &byte, 1);
        (void)written;
    }
}
} // namespace

Daemon::Daemon(QString socketPath, QObject *parent) : QObject(parent), m_socketPath(std::move(socketPath))
{ }

Daemon::~Daemon()
{
    stop();
}

bool Daemon::start(QString *error)
{
    QString pathError;
    if (!Qqk::Core::ensureSocketDirectory(m_socketPath, &pathError)) {
        if (error) {
            *error = pathError;
        }
        return false;
    }

    m_lockFile = std::make_unique<QLockFile>(Qqk::Core::daemonLockPath(m_socketPath));
    m_lockFile->setStaleLockTime(30000);
    if (!m_lockFile->tryLock(0)) {
        if (error) {
            *error = QStringLiteral("another qqk daemon is already running for this socket");
        }
        m_lockFile.reset();
        return false;
    }

    QLocalServer::removeServer(m_socketPath);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    m_server.setMaxPendingConnections(32);

    connect(&m_server, &QLocalServer::newConnection, this, &Daemon::acceptConnections);
    if (!m_server.listen(m_socketPath)) {
        if (error) {
            *error = QStringLiteral("cannot listen on %1: %2").arg(m_socketPath, m_server.errorString());
        }
        m_server.close();
        m_lockFile->unlock();
        m_lockFile.reset();
        return false;
    }

    m_workspace = new Qqk::Core::Workspace(this);
    connect(m_workspace, &Qqk::Core::Workspace::output, this, &Daemon::broadcastOutput);
    connect(m_workspace, &Qqk::Core::Workspace::paneResized, this, &Daemon::onPaneResized);
    connect(m_workspace, &Qqk::Core::Workspace::paneCreated, this, &Daemon::onPaneCreated);
    connect(m_workspace, &Qqk::Core::Workspace::activeChanged, this, &Daemon::onActiveChanged);
    connect(m_workspace, &Qqk::Core::Workspace::stateChanged, this, [this] {
        broadcastEvent(QStringLiteral("workspace_state"), m_workspace->stateJson());
    });
    connect(m_workspace, &Qqk::Core::Workspace::paneExited, this, [](quint32 paneId) { qCInfo(lcDaemon) << "pane exited:" << paneId; });

    const Qqk::Core::SessionProfile profile = Qqk::Core::defaultSessionProfile();
    QString workspaceError;
    if (!m_workspace->start(profile, &workspaceError)) {
        if (error) {
            *error = workspaceError;
        }
        stop();
        return false;
    }

    installSignalHandlers();
    qCInfo(lcDaemon) << "listening on" << m_socketPath << "pid" << QCoreApplication::applicationPid();
    return true;
}

void Daemon::stop()
{
    m_server.close();

    const QList<ClientConnection *> clients = m_clients;
    m_clients.clear();
    for (ClientConnection *client : clients) {
        client->close();
    }

    if (m_workspace) {
        m_workspace->stop();
        m_workspace->deleteLater();
        m_workspace = nullptr;
    }

    removeSignalHandlers();

    QLocalServer::removeServer(m_socketPath);
    if (m_lockFile) {
        m_lockFile->unlock();
        m_lockFile.reset();
    }
}

QString Daemon::socketPath() const
{
    return m_socketPath;
}

void Daemon::acceptConnections()
{
    while (m_server.hasPendingConnections()) {
        QLocalSocket *socket = m_server.nextPendingConnection();
        if (!socket) {
            return;
        }

        if (!peerUidMatches(socket)) {
            qCWarning(lcDaemon) << "rejecting local connection from a different uid";
            socket->disconnectFromServer();
            socket->deleteLater();
            continue;
        }

        auto *client = new ClientConnection(socket, m_workspace, this);
        connect(client, &ClientConnection::closed, this, &Daemon::onClientClosed);
        m_clients.append(client);
        client->start();
    }
}

void Daemon::onClientClosed(ClientConnection *connection)
{
    m_clients.removeAll(connection);
}

void Daemon::onPaneResized(quint32 paneId, const QSize &size, quint64 revision)
{
    QJsonObject sizeObject;
    sizeObject.insert(QStringLiteral("cols"), size.width());
    sizeObject.insert(QStringLiteral("rows"), size.height());

    QJsonObject data;
    data.insert(QStringLiteral("pane"), static_cast<int>(paneId));
    data.insert(QStringLiteral("size"), sizeObject);
    data.insert(QStringLiteral("revision"), static_cast<qint64>(revision));
    broadcastEvent(QStringLiteral("pane_resized"), data);
}

void Daemon::onPaneCreated(quint32 paneId)
{
    const QList<ClientConnection *> clients = m_clients;
    for (ClientConnection *client : clients) {
        if (client->isAttached()) {
            client->sendSnapshot(paneId);
        }
    }
}

void Daemon::onActiveChanged(const QString &tabId, quint32 paneId, quint64 revision)
{
    QJsonObject data;
    data.insert(QStringLiteral("tab"), tabId);
    data.insert(QStringLiteral("pane"), static_cast<int>(paneId));
    data.insert(QStringLiteral("revision"), static_cast<qint64>(revision));
    broadcastEvent(QStringLiteral("active_changed"), data);
}

void Daemon::onSignal()
{
    if (m_signalNotifier) {
        char buffer[64];
        const ssize_t count = ::read(m_signalFds[0], buffer, sizeof(buffer));
        (void)count;
    }
    qCInfo(lcDaemon) << "termination signal received";
    QCoreApplication::quit();
}

bool Daemon::peerUidMatches(QLocalSocket *socket) const
{
    const int socketFd = static_cast<int>(socket->socketDescriptor());
    if (socketFd < 0) {
        return false;
    }

    struct ucred credentials {};
    socklen_t length = sizeof(credentials);
    if (::getsockopt(socketFd, SOL_SOCKET, SO_PEERCRED, &credentials, &length) != 0) {
        return false;
    }

    return credentials.uid == ::getuid();
}

void Daemon::installSignalHandlers()
{
    if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, m_signalFds) != 0) {
        qCWarning(lcDaemon) << "cannot create signal socket pair";
        return;
    }

    m_signalNotifier = new QSocketNotifier(m_signalFds[0], QSocketNotifier::Read, this);
    connect(m_signalNotifier, &QSocketNotifier::activated, this, &Daemon::onSignal);

    g_signalWriteFd = m_signalFds[1];
    std::signal(SIGTERM, &handleTerminationSignal);
    std::signal(SIGINT, &handleTerminationSignal);
    std::signal(SIGHUP, &handleTerminationSignal);
}

void Daemon::removeSignalHandlers()
{
    std::signal(SIGTERM, SIG_DFL);
    std::signal(SIGINT, SIG_DFL);
    std::signal(SIGHUP, SIG_DFL);
    g_signalWriteFd = -1;

    delete m_signalNotifier;
    m_signalNotifier = nullptr;

    if (m_signalFds[0] >= 0) {
        ::close(m_signalFds[0]);
        m_signalFds[0] = -1;
    }
    if (m_signalFds[1] >= 0) {
        ::close(m_signalFds[1]);
        m_signalFds[1] = -1;
    }
}

void Daemon::broadcastEvent(const QString &event, const QJsonObject &data)
{
    const QList<ClientConnection *> clients = m_clients;
    for (ClientConnection *client : clients) {
        if (client->isAttached()) {
            client->sendEvent(event, data);
        }
    }
}

void Daemon::broadcastOutput(quint32 paneId, const QByteArray &data)
{
    const QList<ClientConnection *> clients = m_clients;
    for (ClientConnection *client : clients) {
        if (client->isAttached()) {
            client->sendData(paneId, data);
        }
    }
}
} // namespace Qqk::Daemon
