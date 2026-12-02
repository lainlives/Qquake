// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "core/terminalmodel.h"
#include "proto/frame.h"

#include <QByteArray>
#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QSize>
#include <QString>

namespace Qqk::Client
{
/**
 * GUI-side daemon connection. Owns the client's mirror emulation and translates
 * binary terminal data into a TerminalModel.
 */
class Connection : public QObject
{
    Q_OBJECT

public:
    explicit Connection(QString socketPath, QObject *parent = nullptr);
    ~Connection() override;

    void start();
    void stop();

    Qqk::Core::TerminalModel *model();
    QString socketPath() const;
    bool isAttached() const;

    void sendInput(const QByteArray &data);
    void sendResize(const QSize &size);
    void requestSize(const QSize &size);

Q_SIGNALS:
    void attached();
    void disconnected();
    void connectionFailed(const QString &message);
    void terminalResized(const QSize &size);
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
    void requestAttach();
    void fail(const QString &message);

    QString m_socketPath;
    QLocalSocket m_socket;
    Qqk::Core::TerminalModel m_model;
    QByteArray m_buffer;
    QString m_connectionId;
    QString m_clientId;
    quint32 m_paneId = 0;
    qint64 m_nextRequestId = 1;
    qint64 m_helloRequestId = 0;
    qint64 m_attachRequestId = 0;
    int m_historyLimit = 10000;
    QSize m_size {80, 24};
    bool m_helloDone = false;
    bool m_attachRequested = false;
    bool m_attached = false;
};
} // namespace Qqk::Client
