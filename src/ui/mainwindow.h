// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include "ui/colorscheme.h"
#include <QMainWindow>
#include <QStringList>
#include <Qt>

class QLabel;
class QMenu;
class QLineEdit;
class QToolBar;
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
    void rebuildProfileMenu(const QStringList &profiles);
    void showSearch();
    void searchNext();
    void searchPrevious();

private:
    void createActions();
    QString tabTitle(const QJsonObject &tab) const;
    void updateWindowTitle();
    QWidget *buildLayout(const QJsonObject &node, QHash<quint32, TerminalView *> &views);
    QSize gridSizeForLayout(const QJsonObject &node) const;
    QString currentTabId() const;
    QJsonObject currentLayout() const;
    void setActivePane(quint32 paneId);
    void applyColorScheme(const QString &name);
    void applyKeyboardLayout(const QString &name);

    Qqk::Client::Connection *m_connection;
    QTabWidget *m_tabs;
    QHash<quint32, TerminalView *> m_views;
    QStringList m_tabIds;
    QJsonObject m_workspace;
    QLabel *m_status;
    QMenu *m_profileMenu = nullptr;
    QToolBar *m_searchBar = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QTimer *m_resizeTimer;
    Qqk::Ui::ColorSchemeData m_colorScheme;
    QString m_colorSchemeName;
    QString m_keyboardLayoutName = QStringLiteral("default");
    quint32 m_activePane = 0;
    bool m_rebuilding = false;
};
} // namespace Qqk::Ui
