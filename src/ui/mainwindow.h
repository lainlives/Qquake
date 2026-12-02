// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMainWindow>
#include <QStringList>
#include <Qt>

class QLabel;
class QTabWidget;
class QTimer;

namespace Qqk::Client
{
class Connection;
}

namespace Qqk::Ui
{
class TerminalView;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(Qqk::Client::Connection *connection, QWidget *parent = nullptr);
    ~MainWindow() override;

    TerminalView *terminalView(quint32 paneId) const;

private Q_SLOTS:
    void rebuildWorkspace(const QJsonObject &workspace, const QJsonArray &panes);
    void onTabChanged(int index);
    void onTabCloseRequested(int index);
    void onTabRenamed(int index);
    void newTab();
    void closeCurrentTab();
    void splitActiveRight();
    void splitActiveDown();
    void closeActivePane();
    void scheduleResize();
    void applyScheduledResize();
    void showConnectionError(const QString &message);
    void showAttached();
    void showDisconnected();

private:
    void createActions();
    QString tabTitle(const QJsonObject &tab) const;
    void updateWindowTitle();
    QWidget *buildLayout(const QJsonObject &node, QHash<quint32, TerminalView *> &views);
    QSize gridSizeForLayout(const QJsonObject &node) const;
    QString currentTabId() const;
    QJsonObject currentLayout() const;
    void setActivePane(quint32 paneId);

    Qqk::Client::Connection *m_connection;
    QTabWidget *m_tabs;
    QHash<quint32, TerminalView *> m_views;
    QStringList m_tabIds;
    QJsonObject m_workspace;
    QLabel *m_status;
    QTimer *m_resizeTimer;
    quint32 m_activePane = 0;
    bool m_rebuilding = false;
};
} // namespace Qqk::Ui
