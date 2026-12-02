// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "ui/mainwindow.h"

#include "client/connection.h"
#include "ui/terminalview.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>

namespace Qqk::Ui
{
MainWindow::MainWindow(Qqk::Client::Connection *connection, QWidget *parent)
    : QMainWindow(parent), m_connection(connection), m_terminalView(new TerminalView(this)),
      m_status(new QLabel(QStringLiteral("connecting"), this))
{
    setWindowTitle(QStringLiteral("Qquake"));
    setCentralWidget(m_terminalView);
    statusBar()->addWidget(m_status);

    m_terminalView->setModel(m_connection->model());
    m_terminalView->setFocus();

    connect(m_terminalView, &TerminalView::inputReceived, m_connection, &Qqk::Client::Connection::sendInput);
    connect(m_terminalView, &TerminalView::sizeChanged, m_connection, &Qqk::Client::Connection::requestSize);
    connect(m_connection, &Qqk::Client::Connection::attached, this, &MainWindow::showAttached);
    connect(m_connection, &Qqk::Client::Connection::disconnected, this, &MainWindow::showDisconnected);
    connect(m_connection, &Qqk::Client::Connection::connectionFailed, this, &MainWindow::showConnectionError);
    connect(m_connection, &Qqk::Client::Connection::errorOccurred, this, [this](const QString &message) {
        statusBar()->showMessage(message, 5000);
    });

    createActions();
    resize(920, 620);
}

MainWindow::~MainWindow() = default;

TerminalView *MainWindow::terminalView() const
{
    return m_terminalView;
}

void MainWindow::createActions()
{
    auto *quitAction = new QAction(QStringLiteral("&Quit"), this);
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);

    auto *pasteAction = new QAction(QStringLiteral("&Paste"), this);
    pasteAction->setShortcut(QKeySequence::Paste);
    connect(pasteAction, &QAction::triggered, this, [this] {
        const QString text = QApplication::clipboard()->text();
        if (!text.isEmpty()) {
            m_connection->sendInput(text.toUtf8());
        }
    });

    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("&File"));
    fileMenu->addAction(quitAction);

    QMenu *editMenu = menuBar()->addMenu(QStringLiteral("&Edit"));
    editMenu->addAction(pasteAction);
}

void MainWindow::showConnectionError(const QString &message)
{
    m_status->setText(QStringLiteral("disconnected"));
    QMessageBox::critical(this, QStringLiteral("Qquake"), message);
}

void MainWindow::showAttached()
{
    m_status->setText(QStringLiteral("attached"));
    m_terminalView->setFocus();
}

void MainWindow::showDisconnected()
{
    m_status->setText(QStringLiteral("disconnected"));
}
} // namespace Qqk::Ui
