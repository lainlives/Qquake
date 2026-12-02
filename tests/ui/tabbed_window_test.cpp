// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "client/connection.h"
#include "ui/mainwindow.h"
#include "ui/terminalview.h"

#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSignalSpy>
#include <QSplitter>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>

class TabbedWindowTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void createsAndClosesTabs();

private:
    QProcess m_daemon;
    QTemporaryDir m_dir;
    QString m_socketPath;
};

void TabbedWindowTest::initTestCase()
{
    QVERIFY(m_dir.isValid());
    m_socketPath = m_dir.filePath(QStringLiteral("daemon.sock"));

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("SHELL"), QStringLiteral("/bin/sh"));
    environment.insert(QStringLiteral("TERM"), QStringLiteral("xterm-256color"));

    m_daemon.setProcessEnvironment(environment);
    m_daemon.setProcessChannelMode(QProcess::MergedChannels);
    m_daemon.setProgram(QStringLiteral(QQK_BINARY));
    m_daemon.setArguments({QStringLiteral("daemon"), QStringLiteral("--socket"), m_socketPath});
    m_daemon.start();
    QVERIFY2(m_daemon.waitForStarted(5000), qPrintable(m_daemon.errorString()));

    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(m_socketPath), 5000);
}

void TabbedWindowTest::cleanupTestCase()
{
    if (m_daemon.state() != QProcess::NotRunning) {
        m_daemon.terminate();
        if (!m_daemon.waitForFinished(5000)) {
            m_daemon.kill();
            m_daemon.waitForFinished(2000);
        }
    }
}

void TabbedWindowTest::createsAndClosesTabs()
{
    Qqk::Client::Connection connection(m_socketPath);
    Qqk::Ui::MainWindow window(&connection);
    QSignalSpy attachedSpy(&connection, &Qqk::Client::Connection::attached);

    window.show();
    connection.start();
    QVERIFY2(attachedSpy.wait(5000), "window client did not attach");

    auto *tabs = window.findChild<QTabWidget *>();
    QVERIFY(tabs);
    QTRY_VERIFY_WITH_TIMEOUT(tabs->count() == 1, 3000);

    const QJsonArray initialTabs = connection.workspaceJson().value(QStringLiteral("tabs")).toArray();
    QVERIFY(!initialTabs.isEmpty());
    const QString firstTab = initialTabs.at(0).toObject().value(QStringLiteral("id")).toString();
    const quint32 firstPane = static_cast<quint32>(initialTabs.at(0).toObject().value(QStringLiteral("active_pane")).toInt());

    connection.requestNewPane(firstTab, firstPane, Qt::Horizontal, 0.5);
    QTRY_VERIFY_WITH_TIMEOUT(window.findChildren<Qqk::Ui::TerminalView *>().size() == 2, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(!window.findChildren<QSplitter *>().isEmpty(), 3000);

    quint32 splitPane = 0;
    for (const QJsonValue &paneValue : connection.panesJson()) {
        const quint32 paneId = static_cast<quint32>(paneValue.toObject().value(QStringLiteral("id")).toInt());
        if (paneId != firstPane) {
            splitPane = paneId;
        }
    }
    QVERIFY(splitPane > 0);
    connection.requestClosePane(splitPane);
    QTRY_VERIFY_WITH_TIMEOUT(window.findChildren<Qqk::Ui::TerminalView *>().size() == 1, 5000);

    connection.requestNewTab();
    QTRY_VERIFY_WITH_TIMEOUT(tabs->count() == 2, 5000);

    const QString activeTab = connection.workspaceJson().value(QStringLiteral("active_tab")).toString();
    QVERIFY(!activeTab.isEmpty());
    connection.requestCloseTab(activeTab);
    QTRY_VERIFY_WITH_TIMEOUT(tabs->count() == 1, 5000);
}

QTEST_MAIN(TabbedWindowTest)

#include "tabbed_window_test.moc"
