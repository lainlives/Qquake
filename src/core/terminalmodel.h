// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QByteArray>
#include <QObject>
#include <QSize>
#include <QString>

#include <memory>

namespace Konsole
{
class Screen;
class ScreenWindow;
class Vt102Emulation;
} // namespace Konsole

namespace Qqk::Core
{
/**
 * Headless terminal state for one pane. Owns a Konsole Vt102Emulation and a
 * capped in-memory history, and emits canonical ANSI snapshots for clients.
 */
class TerminalModel : public QObject
{
    Q_OBJECT

public:
    explicit TerminalModel(QObject *parent = nullptr);
    ~TerminalModel() override;

    bool reset(int columns, int rows, int historyLimit, QString *error = nullptr);
    void setSize(int columns, int rows);
    void receive(const QByteArray &data);
    void reset();

    QByteArray canonicalSnapshot() const;
    QString plainText() const;

    Konsole::Screen *screen() const;
    Konsole::ScreenWindow *window() const;

    QSize size() const;
    int columns() const;
    int rows() const;
    int historyLines() const;
    int cursorColumn() const;
    int cursorRow() const;
    bool isAlternateScreen() const;

Q_SIGNALS:
    void contentChanged();

private:
    std::unique_ptr<Konsole::Vt102Emulation> m_emulation;
    Konsole::ScreenWindow *m_window = nullptr;
    int m_columns = 80;
    int m_rows = 24;
    int m_historyLimit = 10000;
};
} // namespace Qqk::Core
