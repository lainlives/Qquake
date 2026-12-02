// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "ui/mainwindow.h"

#include "client/connection.h"
#include "ui/colorscheme.h"
#include "ui/keyboardlayout.h"
#include "ui/terminalview.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QToolBar>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QShortcut>
#include <QMenu>
#include <QSplitter>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>

#include <algorithm>

namespace Qqk::Ui
{
MainWindow::MainWindow(Qqk::Client::Connection *connection, QWidget *parent)
    : QMainWindow(parent), m_connection(connection), m_tabs(new QTabWidget(this)), m_status(new QLabel(QStringLiteral("connecting"), this)),
      m_resizeTimer(new QTimer(this))
{
    setWindowTitle(QStringLiteral("Qquake"));
    m_tabs->setTabsClosable(true);
    m_tabs->setMovable(true);
    m_tabs->setDocumentMode(true);
    setCentralWidget(m_tabs);
    statusBar()->addWidget(m_status);

    m_searchBar = addToolBar(QStringLiteral("Search"));
    m_searchBar->setVisible(false);
    m_searchEdit = new QLineEdit(m_searchBar);
    m_searchEdit->setPlaceholderText(QStringLiteral("Find in terminal"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchBar->addWidget(m_searchEdit);
    QAction *nextAction = m_searchBar->addAction(QStringLiteral("Next"));
    QAction *previousAction = m_searchBar->addAction(QStringLiteral("Previous"));
    connect(nextAction, &QAction::triggered, this, &MainWindow::searchNext);
    connect(previousAction, &QAction::triggered, this, &MainWindow::searchPrevious);
    connect(m_searchEdit, &QLineEdit::returnPressed, this, [this] {
        if (QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier)) {
            searchPrevious();
        } else {
            searchNext();
        }
    });
    auto *escapeShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), m_searchBar);
    connect(escapeShortcut, &QShortcut::activated, this, [this] { m_searchBar->setVisible(false); });

    m_resizeTimer->setSingleShot(true);
    m_resizeTimer->setInterval(20);
    connect(m_resizeTimer, &QTimer::timeout, this, &MainWindow::applyScheduledResize);

    connect(m_tabs, &QTabWidget::currentChanged, this, &MainWindow::onTabChanged);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &MainWindow::onTabCloseRequested);
    connect(m_tabs->tabBar(), &QTabBar::tabBarDoubleClicked, this, &MainWindow::onTabRenamed);
    connect(m_tabs->tabBar(), &QTabBar::tabMoved, this, [this](int from, int to) {
        if (m_rebuilding || from < 0 || from >= m_tabIds.size()) {
            return;
        }
        m_connection->requestMoveTab(m_tabIds.at(from), to);
    });
    connect(m_connection, &Qqk::Client::Connection::workspaceChanged, this, &MainWindow::rebuildWorkspace);
    connect(m_connection, &Qqk::Client::Connection::activeChanged, this, [this](const QString &tabId, quint32 paneId) {
        setActivePane(paneId);
        if (m_rebuilding) {
            return;
        }
        const int index = m_tabIds.indexOf(tabId);
        if (index >= 0 && m_tabs->currentIndex() != index) {
            m_rebuilding = true;
            m_tabs->setCurrentIndex(index);
            m_rebuilding = false;
            scheduleResize();
        }
    });
    connect(m_connection, &Qqk::Client::Connection::paneResized, this, [this](quint32, const QSize &) { scheduleResize(); });
    connect(m_connection, &Qqk::Client::Connection::attached, this, &MainWindow::showAttached);
    connect(m_connection, &Qqk::Client::Connection::disconnected, this, &MainWindow::showDisconnected);
    connect(m_connection, &Qqk::Client::Connection::connectionFailed, this, &MainWindow::showConnectionError);
    connect(m_connection, &Qqk::Client::Connection::errorOccurred, this, [this](const QString &message) {
        statusBar()->showMessage(message, 5000);
    });
    connect(m_connection, &Qqk::Client::Connection::profilesAvailable, this, &MainWindow::rebuildProfileMenu);

    createActions();
    resize(920, 620);
}

MainWindow::~MainWindow() = default;

TerminalView *MainWindow::terminalView(quint32 paneId) const
{
    return m_views.value(paneId, nullptr);
}

void MainWindow::createActions()
{
    auto *newTabAction = new QAction(QStringLiteral("New &Tab"), this);
    newTabAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+T")));
    connect(newTabAction, &QAction::triggered, this, &MainWindow::newTab);

    auto *closeTabAction = new QAction(QStringLiteral("&Close Tab"), this);
    closeTabAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+W")));
    connect(closeTabAction, &QAction::triggered, this, &MainWindow::closeCurrentTab);

    auto *splitRightAction = new QAction(QStringLiteral("Split &Right"), this);
    splitRightAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Right")));
    connect(splitRightAction, &QAction::triggered, this, &MainWindow::splitActiveRight);

    auto *splitDownAction = new QAction(QStringLiteral("Split &Down"), this);
    splitDownAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Down")));
    connect(splitDownAction, &QAction::triggered, this, &MainWindow::splitActiveDown);

    auto *closePaneAction = new QAction(QStringLiteral("Close Pane"), this);
    closePaneAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+X")));
    connect(closePaneAction, &QAction::triggered, this, &MainWindow::closeActivePane);

    auto *quitAction = new QAction(QStringLiteral("&Quit"), this);
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);

    auto *findAction = new QAction(QStringLiteral("&Find"), this);
    findAction->setShortcut(QKeySequence::Find);
    connect(findAction, &QAction::triggered, this, &MainWindow::showSearch);

    auto *copyAction = new QAction(QStringLiteral("&Copy"), this);
    copyAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+C")));
    connect(copyAction, &QAction::triggered, this, [this] {
        if (auto *view = m_views.value(m_activePane, nullptr)) {
            view->copySelection();
        }
    });

    auto *pasteAction = new QAction(QStringLiteral("&Paste"), this);
    pasteAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+V")));
    connect(pasteAction, &QAction::triggered, this, [this] {
        const QString text = QApplication::clipboard()->text();
        if (!text.isEmpty() && m_activePane != 0) {
            m_connection->sendInput(m_activePane, text.toUtf8());
        }
    });

    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("&File"));
    fileMenu->addAction(newTabAction);
    m_profileMenu = fileMenu->addMenu(QStringLiteral("New Tab with Profile"));
    m_profileMenu->setEnabled(false);
    fileMenu->addAction(closeTabAction);

    QMenu *viewMenu = menuBar()->addMenu(QStringLiteral("&View"));
    viewMenu->addAction(splitRightAction);
    viewMenu->addAction(splitDownAction);
    viewMenu->addAction(closePaneAction);

    QMenu *schemeMenu = viewMenu->addMenu(QStringLiteral("Color Scheme"));
    QStringList colorNames = ColorSchemeStore::instance().names();
    if (!colorNames.contains(m_colorSchemeName)) {
        colorNames.prepend(m_colorSchemeName);
    }
    for (const QString &name : std::as_const(colorNames)) {
        QAction *action = schemeMenu->addAction(name);
        action->setCheckable(true);
        action->setChecked(name == m_colorSchemeName);
        connect(action, &QAction::triggered, this, [this, name] { applyColorScheme(name); });
    }

    QMenu *keyboardMenu = viewMenu->addMenu(QStringLiteral("Keyboard Layout"));
    QStringList keyboardNames = KeyboardLayoutStore::instance().names();
    if (!keyboardNames.contains(m_keyboardLayoutName)) {
        keyboardNames.prepend(m_keyboardLayoutName);
    }
    for (const QString &name : std::as_const(keyboardNames)) {
        QAction *action = keyboardMenu->addAction(name);
        action->setCheckable(true);
        action->setChecked(name == m_keyboardLayoutName);
        connect(action, &QAction::triggered, this, [this, name] { applyKeyboardLayout(name); });
    }

    QMenu *editMenu = menuBar()->addMenu(QStringLiteral("&Edit"));
    editMenu->addAction(findAction);
    editMenu->addAction(copyAction);
    editMenu->addAction(pasteAction);

    fileMenu->addSeparator();
    fileMenu->addAction(quitAction);
}

void MainWindow::rebuildWorkspace(const QJsonObject &workspace, const QJsonArray &panes)
{
    Q_UNUSED(panes)
    m_workspace = workspace;
    const QString activeTab = workspace.value(QStringLiteral("active_tab")).toString();

    m_rebuilding = true;
    while (m_tabs->count() > 0) {
        QWidget *page = m_tabs->widget(0);
        m_tabs->removeTab(0);
        page->deleteLater();
    }
    m_views.clear();
    m_tabIds.clear();

    const QJsonArray tabs = workspace.value(QStringLiteral("tabs")).toArray();
    for (const QJsonValue &tabValue : tabs) {
        const QJsonObject tab = tabValue.toObject();
        const QString tabId = tab.value(QStringLiteral("id")).toString();
        QWidget *page = buildLayout(tab.value(QStringLiteral("layout")).toObject(), m_views);
        m_tabs->addTab(page, tabTitle(tab));
        m_tabIds.append(tabId);
    }

    const int activeIndex = m_tabIds.indexOf(activeTab);
    if (activeIndex >= 0) {
        m_tabs->setCurrentIndex(activeIndex);
        const QJsonObject activeTabObject = tabs.at(activeIndex).toObject();
        setActivePane(static_cast<quint32>(activeTabObject.value(QStringLiteral("active_pane")).toInt()));
    }
    m_rebuilding = false;

    if (TerminalView *activeView = m_views.value(m_activePane, nullptr)) {
        activeView->setFocus();
    }
    scheduleResize();
    updateWindowTitle();
}

QWidget *MainWindow::buildLayout(const QJsonObject &node, QHash<quint32, TerminalView *> &views)
{
    if (node.value(QStringLiteral("type")).toString() == QStringLiteral("split")) {
        auto *splitter = new QSplitter(node.value(QStringLiteral("orientation")).toString() == QStringLiteral("column") ? Qt::Vertical
                                                                                                                        : Qt::Horizontal);
        splitter->setChildrenCollapsible(false);
        splitter->addWidget(buildLayout(node.value(QStringLiteral("first")).toObject(), views));
        splitter->addWidget(buildLayout(node.value(QStringLiteral("second")).toObject(), views));

        const QString nodeId = node.value(QStringLiteral("id")).toString();
        const double ratio = std::clamp(node.value(QStringLiteral("ratio")).toDouble(0.5), 0.05, 0.95);
        splitter->setSizes({static_cast<int>(1000 * ratio), static_cast<int>(1000 * (1.0 - ratio))});
        connect(splitter, &QSplitter::splitterMoved, this, [this, nodeId, splitter](int, int) {
            if (m_rebuilding) {
                return;
            }
            const QList<int> sizes = splitter->sizes();
            const int total = sizes.value(0) + sizes.value(1);
            if (total <= 0) {
                return;
            }
            const double movedRatio = std::clamp(static_cast<double>(sizes.value(0)) / total, 0.05, 0.95);
            QTimer::singleShot(0, this, [this, nodeId, movedRatio] { m_connection->requestResizeSplit(nodeId, movedRatio); });
        });
        return splitter;
    }

    const quint32 paneId = static_cast<quint32>(node.value(QStringLiteral("pane")).toInt());
    auto *view = new TerminalView();
    view->setColorScheme(m_colorScheme);
    view->setKeyboardLayout(m_keyboardLayoutName);
    if (Qqk::Core::TerminalModel *paneModel = m_connection->model(paneId)) {
        view->setModel(paneModel);
    }
    connect(view, &TerminalView::inputReceived, this, [this, paneId](const QByteArray &data) { m_connection->sendInput(paneId, data); });
    connect(view, &TerminalView::sizeChanged, this, [this, paneId](const QSize &) {
        if (m_activePane == paneId || m_activePane == 0) {
            scheduleResize();
        }
    });
    connect(view, &TerminalView::focused, this, [this, paneId] {
        setActivePane(paneId);
        m_connection->requestFocusPane(paneId);
    });
    views.insert(paneId, view);
    return view;
}

QSize MainWindow::gridSizeForLayout(const QJsonObject &node) const
{
    if (node.value(QStringLiteral("type")).toString() != QStringLiteral("split")) {
        const quint32 paneId = static_cast<quint32>(node.value(QStringLiteral("pane")).toInt());
        if (TerminalView *view = m_views.value(paneId, nullptr)) {
            return view->gridSize();
        }
        return QSize(80, 24);
    }

    const QSize first = gridSizeForLayout(node.value(QStringLiteral("first")).toObject());
    const QSize second = gridSizeForLayout(node.value(QStringLiteral("second")).toObject());
    if (node.value(QStringLiteral("orientation")).toString() == QStringLiteral("column")) {
        return QSize(std::max(first.width(), second.width()), first.height() + second.height());
    }
    return QSize(first.width() + second.width(), std::max(first.height(), second.height()));
}

QString MainWindow::currentTabId() const
{
    const int index = m_tabs->currentIndex();
    return (index >= 0 && index < m_tabIds.size()) ? m_tabIds.at(index) : QString();
}

QJsonObject MainWindow::currentLayout() const
{
    const QString tabId = currentTabId();
    for (const QJsonValue &tabValue : m_workspace.value(QStringLiteral("tabs")).toArray()) {
        const QJsonObject tab = tabValue.toObject();
        if (tab.value(QStringLiteral("id")).toString() == tabId) {
            return tab.value(QStringLiteral("layout")).toObject();
        }
    }
    return {};
}

void MainWindow::setActivePane(quint32 paneId)
{
    m_activePane = paneId;
}

void MainWindow::onTabChanged(int index)
{
    if (m_rebuilding || index < 0 || index >= m_tabIds.size()) {
        return;
    }

    m_connection->requestActivateTab(m_tabIds.at(index));
    const QJsonArray tabs = m_workspace.value(QStringLiteral("tabs")).toArray();
    for (const QJsonValue &tabValue : tabs) {
        const QJsonObject tab = tabValue.toObject();
        if (tab.value(QStringLiteral("id")).toString() == m_tabIds.at(index)) {
            setActivePane(static_cast<quint32>(tab.value(QStringLiteral("active_pane")).toInt()));
            break;
        }
    }
    if (TerminalView *activeView = m_views.value(m_activePane, nullptr)) {
        activeView->setFocus();
    }
    scheduleResize();
    updateWindowTitle();
}

void MainWindow::onTabCloseRequested(int index)
{
    if (index < 0 || index >= m_tabIds.size()) {
        return;
    }
    m_connection->requestCloseTab(m_tabIds.at(index));
}

void MainWindow::onTabRenamed(int index)
{
    if (index < 0 || index >= m_tabIds.size()) {
        return;
    }

    bool accepted = false;
    const QString title = QInputDialog::getText(
        this, QStringLiteral("Rename Tab"), QStringLiteral("Title"), QLineEdit::Normal, m_tabs->tabText(index), &accepted);
    if (accepted) {
        m_connection->requestRenameTab(m_tabIds.at(index), title);
    }
}

void MainWindow::newTab()
{
    m_connection->requestNewTab();
}

void MainWindow::closeCurrentTab()
{
    onTabCloseRequested(m_tabs->currentIndex());
}

void MainWindow::splitActiveRight()
{
    if (m_activePane != 0) {
        m_connection->requestNewPane(currentTabId(), m_activePane, Qt::Horizontal, 0.5);
    }
}

void MainWindow::splitActiveDown()
{
    if (m_activePane != 0) {
        m_connection->requestNewPane(currentTabId(), m_activePane, Qt::Vertical, 0.5);
    }
}

void MainWindow::closeActivePane()
{
    if (m_activePane != 0) {
        m_connection->requestClosePane(m_activePane);
    }
}

void MainWindow::applyColorScheme(const QString &name)
{
    ColorSchemeData scheme;
    if (!ColorSchemeStore::instance().scheme(name, &scheme)) {
        return;
    }
    m_colorScheme = scheme;
    m_colorSchemeName = name;
    for (TerminalView *view : std::as_const(m_views)) {
        view->setColorScheme(scheme);
    }
}

void MainWindow::applyKeyboardLayout(const QString &name)
{
    if (KeyboardLayoutStore::instance().translator(name)) {
        m_keyboardLayoutName = name;
        for (TerminalView *view : std::as_const(m_views)) {
            view->setKeyboardLayout(name);
        }
    }
}

void MainWindow::scheduleResize()
{
    if (!m_resizeTimer->isActive()) {
        m_resizeTimer->start();
    }
}

void MainWindow::applyScheduledResize()
{
    const QJsonObject layout = currentLayout();
    if (!layout.isEmpty()) {
        m_connection->requestSize(gridSizeForLayout(layout));
    }
}

QString MainWindow::tabTitle(const QJsonObject &tab) const
{
    const QString overrideTitle = tab.value(QStringLiteral("title_override")).toString();
    if (!overrideTitle.isEmpty()) {
        return overrideTitle;
    }
    const QString autoTitle = tab.value(QStringLiteral("title_auto")).toString();
    return autoTitle.isEmpty() ? QStringLiteral("shell") : autoTitle;
}

void MainWindow::showSearch()
{
    m_searchBar->setVisible(true);
    m_searchEdit->setFocus();
    m_searchEdit->selectAll();
}

void MainWindow::searchNext()
{
    if (auto *view = m_views.value(m_activePane, nullptr)) {
        if (!view->findNext(m_searchEdit->text(), false)) {
            QApplication::beep();
        }
    }
}

void MainWindow::searchPrevious()
{
    if (auto *view = m_views.value(m_activePane, nullptr)) {
        if (!view->findNext(m_searchEdit->text(), true)) {
            QApplication::beep();
        }
    }
}

void MainWindow::rebuildProfileMenu(const QStringList &profiles)
{
    if (!m_profileMenu) {
        return;
    }
    m_profileMenu->clear();
    for (const QString &profile : profiles) {
        QAction *action = m_profileMenu->addAction(profile);
        connect(action, &QAction::triggered, this, [this, profile] { m_connection->requestNewTab(profile); });
    }
    m_profileMenu->setEnabled(!profiles.isEmpty());
}

void MainWindow::updateWindowTitle()
{
    const QString tab = m_tabs->tabText(m_tabs->currentIndex());
    setWindowTitle(tab.isEmpty() ? QStringLiteral("Qquake") : QStringLiteral("%1 — Qquake").arg(tab));
}

void MainWindow::showConnectionError(const QString &message)
{
    m_status->setText(QStringLiteral("disconnected"));
    QMessageBox::critical(this, QStringLiteral("Qquake"), message);
}

void MainWindow::showAttached()
{
    m_status->setText(QStringLiteral("attached"));
    if (TerminalView *activeView = m_views.value(m_activePane, nullptr)) {
        activeView->setFocus();
    }
}

void MainWindow::showDisconnected()
{
    m_status->setText(QStringLiteral("disconnected"));
}
} // namespace Qqk::Ui
