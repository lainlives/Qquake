// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "proto/frame.h"

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QSet>
#include <QSize>
#include <QString>
#include <QStringList>
#include <Qt>

namespace Qqk::Core
{
class TerminalModel;
}

namespace Qqk::Client
{
/**
 * GUI-side daemon connection. Keeps one TerminalModel per pane and exposes the
 * shared tab/layout state to the window.
 */
class Connection : public QObject
{
    Q_OBJECT

public:
    explicit Connection(QString socketPath, QObject *parent = nullptr);
    ~Connection() override;

    void start();
    void stop();

    Qqk::Core::TerminalModel *model(quint32 paneId) const;
    QJsonObject workspaceJson() const;
    QJsonArray panesJson() const;
    QString socketPath() const;
    bool isAttached() const;

    void sendInput(quint32 paneId, const QByteArray &data);
    void sendResize(const QSize &size);
    void requestSize(const QSize &size);

    void requestNewTab(const QString &profile = {});
    void requestListProfiles();
    void requestCloseTab(const QString &tabId);
    void requestRenameTab(const QString &tabId, const QString &title);
    void requestMoveTab(const QString &tabId, int index);
    void requestActivateTab(const QString &tabId);
    void requestFocusPane(quint32 paneId);
    void requestNewPane(const QString &tabId, quint32 targetPaneId, Qt::Orientation orientation, double ratio = 0.5);
    void requestClosePane(quint32 paneId);
    void requestResizeSplit(const QString &nodeId, double ratio);

Q_SIGNALS:
    void attached();
    void disconnected();
    void connectionFailed(const QString &message);
    void workspaceChanged(const QJsonObject &workspace, const QJsonArray &panes);
    void activeChanged(const QString &tabId, quint32 paneId);
    void profilesAvailable(const QStringList &profiles);
    void paneResized(quint32 paneId, const QSize &size);
    void errorOccurred(const QString &message);

private Q_SLOTS:
    void onConnected();
    void onReadyRead();
    void onDisconnected();
    void onErrorOccurred(QLocalSocket::LocalSocketError error);

private:
    void processBuffer();
    void handleJson(const QByteArray &payload);
    void handleBinary(Proto::FrameType type, const QByteArray &payload);
    void sendJson(const QJsonObject &object);
    void sendFrame(Proto::FrameType type, QByteArrayView payload);
    void sendRequest(const QString &operation, const QJsonObject &params = {});
    void requestAttach();
    void syncWorkspace(const QJsonObject &workspace, const QJsonArray &panes);
    void ensureModel(quint32 paneId, const QSize &size, int historyLimit);
    void fail(const QString &message);

    QString m_socketPath;
    QLocalSocket m_socket;
    QHash<quint32, Qqk::Core::TerminalModel *> m_models;
    QJsonObject m_workspaceObject;
    QJsonArray m_panesArray;
    QByteArray m_buffer;
    QString m_connectionId;
    QString m_clientId;
    QString m_activeTab;
    quint32 m_activePane = 0;
    qint64 m_nextRequestId = 1;
    qint64 m_helloRequestId = 0;
    qint64 m_attachRequestId = 0;
    qint64 m_profilesRequestId = 0;
    QSize m_size {80, 24};
    bool m_helloDone = false;
    bool m_attachRequested = false;
    bool m_attached = false;
};
} // namespace Qqk::Client
