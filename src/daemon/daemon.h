// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "proto/frame.h"

#include <QJsonObject>
#include <QList>
#include <QLocalServer>
#include <QObject>
#include <QSize>
#include <QString>

#include <memory>

class QLockFile;
class QLocalSocket;
class QSocketNotifier;

namespace Qqk::Core
{
class Workspace;
}

namespace Qqk::Daemon
{
class ClientConnection;

/**
 * Headless daemon. Owns one workspace, the Unix socket, and the client fanout.
 */
class Daemon : public QObject
{
    Q_OBJECT

public:
    explicit Daemon(QString socketPath, QObject *parent = nullptr);
    ~Daemon() override;

    bool start(QString *error = nullptr);
    void stop();

    QString socketPath() const;

private Q_SLOTS:
    void acceptConnections();
    void onClientClosed(ClientConnection *connection);
    void onPaneResized(quint32 paneId, const QSize &size, quint64 revision);
    void onPaneCreated(quint32 paneId);
    void onActiveChanged(const QString &tabId, quint32 paneId, quint64 revision);
    void onSignal();

private:
    bool peerUidMatches(QLocalSocket *socket) const;
    void installSignalHandlers();
    void removeSignalHandlers();
    void broadcastEvent(const QString &event, const QJsonObject &data);
    void broadcastOutput(quint32 paneId, const QByteArray &data);

    QString m_socketPath;
    QLocalServer m_server;
    std::unique_ptr<QLockFile> m_lockFile;
    Qqk::Core::Workspace *m_workspace = nullptr;
    QList<ClientConnection *> m_clients;
    QSocketNotifier *m_signalNotifier = nullptr;
    int m_signalFds[2] = {-1, -1};
};
} // namespace Qqk::Daemon
