// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "client/connection.h"
#include "core/terminalmodel.h"
#include "proto/frame.h"
#include "proto/messages.h"
#include "proto/preamble.h"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QProcess>
#include <QSignalSpy>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>

using namespace Qqk::Proto;

namespace
{
struct Client {
    QLocalSocket socket;
    QByteArray buffer;
    QByteArray snapshotData;

    bool connectTo(const QString &path)
    {
        socket.connectToServer(path);
        return socket.waitForConnected(5000);
    }

    bool sendJson(const QJsonObject &object)
    {
        const auto frame = encode(FrameType::Json, encodeJson(object));
        if (!frame.has_value()) {
            return false;
        }
        socket.write(*frame);
        return socket.flush();
    }

    bool sendInput(quint32 paneId, const QByteArray &data)
    {
        const auto frame = encode(FrameType::Input, panePayload(paneId, data));
        if (!frame.has_value()) {
            return false;
        }
        socket.write(*frame);
        return socket.flush();
    }

    bool readFrame(FrameType *type, QByteArray *payload, int timeoutMs)
    {
        QElapsedTimer timer;
        timer.start();

        while (timer.elapsed() < timeoutMs) {
            const DecodeResult decoded = decode(buffer);
            if (decoded.error == DecodeError::None && decoded.frame.has_value()) {
                *type = decoded.frame->type;
                *payload = decoded.frame->payload;
                buffer.remove(0, decoded.consumed);
                if (decoded.frame->type == FrameType::Snapshot) {
                    snapshotData.append(decoded.frame->payload.mid(4));
                }
                return true;
            }
            if (decoded.error != DecodeError::NeedMoreData) {
                return false;
            }

            const int remaining = timeoutMs - static_cast<int>(timer.elapsed());
            if (remaining <= 0) {
                break;
            }
            if (!socket.waitForReadyRead(std::min(remaining, 250))) {
                if (socket.state() != QLocalSocket::ConnectedState) {
                    return false;
                }
                continue;
            }
            buffer.append(socket.readAll());
        }
        return false;
    }

    bool waitForResponse(qint64 id, QJsonObject *result, int timeoutMs = 10000)
    {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < timeoutMs) {
            FrameType type = FrameType::Json;
            QByteArray payload;
            if (!readFrame(&type, &payload, timeoutMs - static_cast<int>(timer.elapsed()))) {
                return false;
            }
            if (type != FrameType::Json) {
                continue;
            }
            const QJsonObject object = QJsonDocument::fromJson(payload).object();
            if (!object.contains(QStringLiteral("id")) || object.value(QStringLiteral("id")).toInteger() != id) {
                continue;
            }
            if (!object.value(QStringLiteral("ok")).toBool()) {
                return false;
            }
            *result = object.value(QStringLiteral("result")).toObject();
            return true;
        }
        return false;
    }

    bool waitForEvent(const QString &event, QJsonObject *data, int timeoutMs = 10000)
    {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < timeoutMs) {
            FrameType type = FrameType::Json;
            QByteArray payload;
            if (!readFrame(&type, &payload, timeoutMs - static_cast<int>(timer.elapsed()))) {
                return false;
            }
            if (type != FrameType::Json) {
                continue;
            }
            const QJsonObject object = QJsonDocument::fromJson(payload).object();
            if (object.value(QStringLiteral("event")).toString() == event) {
                *data = object.value(QStringLiteral("data")).toObject();
                return true;
            }
        }
        return false;
    }

    bool waitForOutput(const QByteArray &needle, int timeoutMs = 10000)
    {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < timeoutMs) {
            FrameType type = FrameType::Json;
            QByteArray payload;
            if (!readFrame(&type, &payload, timeoutMs - static_cast<int>(timer.elapsed()))) {
                return false;
            }
            if (type != FrameType::Data) {
                continue;
            }
            const auto paneId = readPaneId(payload);
            if (!paneId.has_value()) {
                continue;
            }
            if (payload.mid(4).contains(needle)) {
                return true;
            }
        }
        return false;
    }

    bool handshakeAndAttach(int columns, int rows, quint32 *paneId)
    {
        snapshotData.clear();

        QJsonObject proto;
        proto.insert(QStringLiteral("major"), 1);
        proto.insert(QStringLiteral("minor"), 0);

        QJsonObject client;
        client.insert(QStringLiteral("id"), QStringLiteral("integration-test"));
        client.insert(QStringLiteral("name"), QStringLiteral("integration-test"));
        client.insert(QStringLiteral("version"), QStringLiteral("0.1.0"));
        client.insert(QStringLiteral("platform"), QStringLiteral("linux"));

        QJsonObject helloParams;
        helloParams.insert(QStringLiteral("proto"), proto);
        helloParams.insert(QStringLiteral("client"), client);
        helloParams.insert(QStringLiteral("capabilities"), QJsonArray {QStringLiteral("ansi-snapshot"), QStringLiteral("control")});

        QJsonObject hello;
        hello.insert(QStringLiteral("id"), 1);
        hello.insert(QStringLiteral("op"), QStringLiteral("hello"));
        hello.insert(QStringLiteral("params"), helloParams);
        if (!sendJson(hello)) {
            return false;
        }

        QJsonObject helloResult;
        if (!waitForResponse(1, &helloResult)) {
            return false;
        }

        QJsonObject size;
        size.insert(QStringLiteral("cols"), columns);
        size.insert(QStringLiteral("rows"), rows);

        QJsonObject attachParams;
        attachParams.insert(QStringLiteral("workspace"), QStringLiteral("main"));
        attachParams.insert(QStringLiteral("role"), QStringLiteral("control"));
        attachParams.insert(QStringLiteral("size"), size);

        QJsonObject attach;
        attach.insert(QStringLiteral("id"), 2);
        attach.insert(QStringLiteral("op"), QStringLiteral("attach"));
        attach.insert(QStringLiteral("params"), attachParams);
        if (!sendJson(attach)) {
            return false;
        }

        QJsonObject attachResult;
        if (!waitForResponse(2, &attachResult)) {
            return false;
        }

        QJsonObject stateData;
        if (!waitForEvent(QStringLiteral("workspace_state"), &stateData)) {
            return false;
        }
        const QJsonArray panes = stateData.value(QStringLiteral("panes")).toArray();
        if (panes.isEmpty()) {
            return false;
        }
        *paneId = static_cast<quint32>(panes.at(0).toObject().value(QStringLiteral("id")).toInt());
        if (*paneId == 0) {
            return false;
        }

        QJsonObject snapshotBegin;
        if (!waitForEvent(QStringLiteral("snapshot_begin"), &snapshotBegin)) {
            return false;
        }

        QJsonObject snapshotEnd;
        if (!waitForEvent(QStringLiteral("snapshot_end"), &snapshotEnd)) {
            return false;
        }

        QJsonObject ready;
        return waitForEvent(QStringLiteral("ready"), &ready);
    }
};

bool waitForProcessBytes(QProcess &process, QByteArray &buffer, qsizetype count, int timeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    while (buffer.size() < count) {
        if (timer.elapsed() >= timeoutMs) {
            return false;
        }
        if (!process.waitForReadyRead(250) && process.state() == QProcess::NotRunning) {
            return false;
        }
        buffer.append(process.readAllStandardOutput());
    }
    return true;
}

bool writeProcessFrame(QProcess &process, FrameType type, QByteArrayView payload)
{
    const auto frame = encode(type, payload);
    if (!frame.has_value()) {
        return false;
    }
    process.write(*frame);
    return process.waitForBytesWritten(2000);
}

bool readProcessFrame(QProcess &process, QByteArray &buffer, FrameType *type, QByteArray *payload, int timeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        const DecodeResult decoded = decode(buffer);
        if (decoded.error == DecodeError::None && decoded.frame.has_value()) {
            *type = decoded.frame->type;
            *payload = decoded.frame->payload;
            buffer.remove(0, decoded.consumed);
            return true;
        }
        if (decoded.error != DecodeError::NeedMoreData) {
            return false;
        }
        if (!process.waitForReadyRead(250) && process.state() == QProcess::NotRunning) {
            return false;
        }
        buffer.append(process.readAllStandardOutput());
    }
    return false;
}
} // namespace

class DaemonIntegrationTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void attachRunResizeReattach();
    void bridgeRelaysProtocol();
    void clientConnectionMirrorsTerminal();

private:
    QProcess m_daemon;
    QTemporaryDir m_dir;
    QString m_socketPath;
};

void DaemonIntegrationTest::initTestCase()
{
    QVERIFY(m_dir.isValid());
    m_socketPath = m_dir.filePath(QStringLiteral("daemon.sock"));

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("SHELL"), QStringLiteral("/bin/sh"));
    environment.insert(QStringLiteral("TERM"), QStringLiteral("xterm-256color"));
    environment.insert(QStringLiteral("QT_LOGGING_RULES"), QStringLiteral("qqk.*=true"));

    m_daemon.setProcessEnvironment(environment);
    m_daemon.setProcessChannelMode(QProcess::MergedChannels);
    m_daemon.setProgram(QStringLiteral(QQK_BINARY));
    m_daemon.setArguments({QStringLiteral("daemon"), QStringLiteral("--socket"), m_socketPath});
    m_daemon.start();

    QVERIFY2(m_daemon.waitForStarted(5000), qPrintable(m_daemon.errorString()));

    for (int attempt = 0; attempt < 100; ++attempt) {
        if (QFileInfo::exists(m_socketPath)) {
            break;
        }
        QTest::qWait(50);
    }
    QVERIFY2(QFileInfo::exists(m_socketPath), qPrintable(QString::fromUtf8(m_daemon.readAll())));
}

void DaemonIntegrationTest::cleanupTestCase()
{
    if (m_daemon.state() != QProcess::NotRunning) {
        m_daemon.terminate();
        if (!m_daemon.waitForFinished(5000)) {
            m_daemon.kill();
            m_daemon.waitForFinished(2000);
        }
    }
}

void DaemonIntegrationTest::attachRunResizeReattach()
{
    Client first;
    QVERIFY2(first.connectTo(m_socketPath), qPrintable(first.socket.errorString()));

    quint32 paneId = 0;
    QVERIFY(first.handshakeAndAttach(120, 40, &paneId));
    QVERIFY(paneId > 0);

    QVERIFY(first.sendInput(paneId, QByteArrayLiteral("printf 'qqk-m1-output\\n'\n")));
    QVERIFY2(first.waitForOutput(QByteArrayLiteral("qqk-m1-output"), 15000), "first attach did not produce output");

    QJsonObject resizeParams;
    resizeParams.insert(QStringLiteral("size"), QJsonObject {{QStringLiteral("cols"), 100}, {QStringLiteral("rows"), 30}});
    QJsonObject resize;
    resize.insert(QStringLiteral("id"), 3);
    resize.insert(QStringLiteral("op"), QStringLiteral("resize"));
    resize.insert(QStringLiteral("params"), resizeParams);
    QVERIFY(first.sendJson(resize));

    QJsonObject resizeResult;
    QVERIFY(first.waitForResponse(3, &resizeResult));
    QVERIFY(resizeResult.value(QStringLiteral("applied")).toBool());
    QCOMPARE(resizeResult.value(QStringLiteral("size")).toObject().value(QStringLiteral("cols")).toInt(), 100);
    QCOMPARE(resizeResult.value(QStringLiteral("size")).toObject().value(QStringLiteral("rows")).toInt(), 30);

    QJsonObject detach;
    detach.insert(QStringLiteral("id"), 4);
    detach.insert(QStringLiteral("op"), QStringLiteral("detach"));
    detach.insert(QStringLiteral("params"), QJsonObject());
    QVERIFY(first.sendJson(detach));
    QJsonObject detachResult;
    QVERIFY(first.waitForResponse(4, &detachResult));
    QVERIFY(first.socket.waitForDisconnected(2000));

    QCOMPARE(m_daemon.state(), QProcess::Running);

    Client second;
    QVERIFY2(second.connectTo(m_socketPath), qPrintable(second.socket.errorString()));
    quint32 reattachedPane = 0;
    QVERIFY(second.handshakeAndAttach(90, 30, &reattachedPane));
    QCOMPARE(reattachedPane, paneId);
    QVERIFY2(second.snapshotData.contains(QByteArrayLiteral("qqk-m1-output")), "snapshot did not replay prior output");

    QVERIFY(second.sendInput(paneId, QByteArrayLiteral("printf 'qqk-reattached\\n'\n")));
    QVERIFY2(second.waitForOutput(QByteArrayLiteral("qqk-reattached"), 15000), "reattach did not produce output");
}

void DaemonIntegrationTest::bridgeRelaysProtocol()
{
    QProcess bridge;
    bridge.setProcessChannelMode(QProcess::SeparateChannels);
    bridge.setProgram(QStringLiteral(QQK_BINARY));
    bridge.setArguments({QStringLiteral("bridge"), QStringLiteral("--socket"), m_socketPath});
    bridge.start();
    QVERIFY2(bridge.waitForStarted(5000), qPrintable(bridge.errorString()));

    QByteArray stdoutBuffer;
    QVERIFY2(waitForProcessBytes(bridge, stdoutBuffer, BridgePreambleSize, 5000),
             qPrintable(QString::fromUtf8(bridge.readAllStandardError())));
    QCOMPARE(stdoutBuffer.left(BridgePreambleSize), bridgePreamble());
    stdoutBuffer.remove(0, BridgePreambleSize);

    QJsonObject proto;
    proto.insert(QStringLiteral("major"), 1);
    proto.insert(QStringLiteral("minor"), 0);

    QJsonObject client;
    client.insert(QStringLiteral("id"), QStringLiteral("bridge-test"));
    client.insert(QStringLiteral("name"), QStringLiteral("bridge-test"));
    client.insert(QStringLiteral("version"), QStringLiteral("0.1.0"));
    client.insert(QStringLiteral("platform"), QStringLiteral("linux"));

    QJsonObject helloParams;
    helloParams.insert(QStringLiteral("proto"), proto);
    helloParams.insert(QStringLiteral("client"), client);
    helloParams.insert(QStringLiteral("capabilities"), QJsonArray {QStringLiteral("ansi-snapshot"), QStringLiteral("control")});

    QJsonObject hello;
    hello.insert(QStringLiteral("id"), 1);
    hello.insert(QStringLiteral("op"), QStringLiteral("hello"));
    hello.insert(QStringLiteral("params"), helloParams);
    QVERIFY(writeProcessFrame(bridge, FrameType::Json, encodeJson(hello)));

    FrameType type = FrameType::Json;
    QByteArray payload;
    QVERIFY2(readProcessFrame(bridge, stdoutBuffer, &type, &payload, 5000), qPrintable(QString::fromUtf8(bridge.readAllStandardError())));
    QVERIFY(type == FrameType::Json);
    const QJsonObject response = QJsonDocument::fromJson(payload).object();
    QCOMPARE(response.value(QStringLiteral("id")).toInteger(), qint64(1));
    QVERIFY(response.value(QStringLiteral("ok")).toBool());

    bridge.terminate();
    if (!bridge.waitForFinished(3000)) {
        bridge.kill();
        bridge.waitForFinished(2000);
    }
}

void DaemonIntegrationTest::clientConnectionMirrorsTerminal()
{
    Qqk::Client::Connection connection(m_socketPath);
    QSignalSpy attachedSpy(&connection, &Qqk::Client::Connection::attached);
    connection.start();
    QVERIFY2(attachedSpy.wait(5000), "client connection did not attach");

    QVERIFY(!connection.panesJson().isEmpty());
    const quint32 firstPane = static_cast<quint32>(connection.panesJson().at(0).toObject().value(QStringLiteral("id")).toInt());
    QVERIFY(firstPane > 0);
    Qqk::Core::TerminalModel *firstModel = connection.model(firstPane);
    QVERIFY(firstModel);

    connection.requestSize(QSize(100, 30));
    QTRY_VERIFY_WITH_TIMEOUT(firstModel->columns() == 100, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(firstModel->rows() == 30, 3000);

    connection.sendInput(firstPane, QByteArrayLiteral("printf 'client-marker\\n'\n"));
    QTRY_VERIFY_WITH_TIMEOUT(firstModel->plainText().contains(QStringLiteral("client-marker")), 5000);

    const QJsonArray initialTabArray = connection.workspaceJson().value(QStringLiteral("tabs")).toArray();
    QVERIFY(!initialTabArray.isEmpty());
    const QString firstTab = initialTabArray.at(0).toObject().value(QStringLiteral("id")).toString();
    connection.requestNewPane(firstTab, firstPane, Qt::Horizontal, 0.5);
    QTRY_VERIFY_WITH_TIMEOUT(connection.panesJson().size() == 2, 5000);

    quint32 splitPane = 0;
    for (const QJsonValue &paneValue : connection.panesJson()) {
        const quint32 paneId = static_cast<quint32>(paneValue.toObject().value(QStringLiteral("id")).toInt());
        if (paneId != firstPane) {
            splitPane = paneId;
        }
    }
    QVERIFY(splitPane > 0);
    QVERIFY(connection.model(splitPane));
    connection.sendInput(splitPane, QByteArrayLiteral("printf 'split-marker\\n'\n"));
    QTRY_VERIFY_WITH_TIMEOUT(connection.model(splitPane)->plainText().contains(QStringLiteral("split-marker")), 5000);
    connection.requestClosePane(splitPane);
    QTRY_VERIFY_WITH_TIMEOUT(connection.panesJson().size() == 1, 5000);

    const int initialTabs = connection.workspaceJson().value(QStringLiteral("tabs")).toArray().size();
    connection.requestNewTab();
    QTRY_VERIFY_WITH_TIMEOUT(connection.workspaceJson().value(QStringLiteral("tabs")).toArray().size() == initialTabs + 1, 5000);

    quint32 secondPane = 0;
    QString secondTab;
    const QJsonArray tabs = connection.workspaceJson().value(QStringLiteral("tabs")).toArray();
    for (const QJsonValue &tabValue : tabs) {
        const QJsonObject tab = tabValue.toObject();
        const quint32 pane = static_cast<quint32>(tab.value(QStringLiteral("active_pane")).toInt());
        if (pane != firstPane) {
            secondPane = pane;
            secondTab = tab.value(QStringLiteral("id")).toString();
            break;
        }
    }
    QVERIFY(secondPane > 0);
    QTRY_VERIFY_WITH_TIMEOUT(connection.model(secondPane) != nullptr, 3000);
    connection.sendInput(secondPane, QByteArrayLiteral("printf 'second-tab\\n'\n"));
    QTRY_VERIFY_WITH_TIMEOUT(connection.model(secondPane)->plainText().contains(QStringLiteral("second-tab")), 5000);

    connection.requestCloseTab(secondTab);
    QTRY_VERIFY_WITH_TIMEOUT(connection.workspaceJson().value(QStringLiteral("tabs")).toArray().size() == initialTabs, 5000);
}

QTEST_GUILESS_MAIN(DaemonIntegrationTest)

#include "daemon_test.moc"
