// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QMainWindow>

class QLabel;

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

    TerminalView *terminalView() const;

private Q_SLOTS:
    void showConnectionError(const QString &message);
    void showAttached();
    void showDisconnected();

private:
    void createActions();

    Qqk::Client::Connection *m_connection;
    TerminalView *m_terminalView;
    QLabel *m_status;
};
} // namespace Qqk::Ui
