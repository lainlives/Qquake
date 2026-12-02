// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "history/HistoryScroll.h"
#include "history/HistoryType.h"

#include <QVector>

#include <memory>

namespace Qqk::Core
{
/** Capped in-memory scrollback for the headless daemon. */
class TerminalHistoryScroll : public Konsole::HistoryScroll
{
public:
    explicit TerminalHistoryScroll(int maxLines);
    ~TerminalHistoryScroll() override;

    bool hasScroll() const override;
    int getLines() const override;
    int getMaxLines() const override;
    int getLineLen(int lineno) const override;
    void getCells(int lineno, int colno, int count, Konsole::Character res[]) const override;
    bool isWrappedLine(int lineno) const override;
    Konsole::LineProperty getLineProperty(int lineno) const override;
    void setLineProperty(int lineno, Konsole::LineProperty property) override;

    void addCells(const Konsole::Character a[], int count) override;
    void addCellsMove(Konsole::Character a[], int count) override;
    void addLine(Konsole::LineProperty property = Konsole::LineProperty()) override;

    void removeCells() override;
    int reflowLines(int columns, std::map<int, int> *deltas = nullptr) override;

private:
    struct Line {
        QVector<Konsole::Character> cells;
        Konsole::LineProperty property;
    };

    QVector<Line> m_lines;
    QVector<Konsole::Character> m_currentLine;
    int m_maxLines;
};

class TerminalHistoryType : public Konsole::HistoryType
{
public:
    explicit TerminalHistoryType(int maxLines);

    bool isEnabled() const override;
    int maximumLineCount() const override;
    void scroll(std::unique_ptr<Konsole::HistoryScroll> &old) const override;

private:
    int m_maxLines;
};
} // namespace Qqk::Core
