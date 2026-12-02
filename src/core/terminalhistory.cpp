// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/terminalhistory.h"

#include <algorithm>

namespace Qqk::Core
{
TerminalHistoryScroll::TerminalHistoryScroll(int maxLines)
    : Konsole::HistoryScroll(new TerminalHistoryType(maxLines)), m_maxLines(std::max(1, maxLines))
{ }

TerminalHistoryScroll::~TerminalHistoryScroll() = default;

bool TerminalHistoryScroll::hasScroll() const
{
    return true;
}

int TerminalHistoryScroll::getLines() const
{
    return m_lines.size();
}

int TerminalHistoryScroll::getMaxLines() const
{
    return m_maxLines;
}

int TerminalHistoryScroll::getLineLen(int lineno) const
{
    if (lineno < 0 || lineno >= m_lines.size()) {
        return 0;
    }
    return m_lines.at(lineno).cells.size();
}

void TerminalHistoryScroll::getCells(int lineno, int colno, int count, Konsole::Character res[]) const
{
    if (lineno < 0 || lineno >= m_lines.size() || count <= 0) {
        return;
    }
    const auto &cells = m_lines.at(lineno).cells;
    const int available = std::max(0, static_cast<int>(cells.size()) - colno);
    const int copied = std::min(count, available);
    for (int index = 0; index < copied; ++index) {
        res[index] = cells.at(colno + index);
    }
    for (int index = copied; index < count; ++index) {
        res[index] = Konsole::Character();
    }
}

bool TerminalHistoryScroll::isWrappedLine(int lineno) const
{
    return getLineProperty(lineno).flags.f.wrapped != 0;
}

Konsole::LineProperty TerminalHistoryScroll::getLineProperty(int lineno) const
{
    if (lineno < 0 || lineno >= m_lines.size()) {
        return Konsole::LineProperty();
    }
    return m_lines.at(lineno).property;
}

void TerminalHistoryScroll::setLineProperty(int lineno, Konsole::LineProperty property)
{
    if (lineno >= 0 && lineno < m_lines.size()) {
        m_lines[lineno].property = property;
    }
}

void TerminalHistoryScroll::addCells(const Konsole::Character a[], int count)
{
    if (count <= 0) {
        return;
    }
    const int oldSize = m_currentLine.size();
    m_currentLine.resize(oldSize + count);
    std::copy_n(a, count, m_currentLine.begin() + oldSize);
}

void TerminalHistoryScroll::addCellsMove(Konsole::Character a[], int count)
{
    addCells(a, count);
}

void TerminalHistoryScroll::addLine(Konsole::LineProperty property)
{
    Line line;
    line.cells = std::move(m_currentLine);
    line.property = property;
    m_lines.append(std::move(line));
    m_currentLine.clear();

    while (m_lines.size() > m_maxLines) {
        m_lines.removeFirst();
    }
}

void TerminalHistoryScroll::removeCells()
{
    m_currentLine.clear();
}

int TerminalHistoryScroll::reflowLines(int columns, std::map<int, int> *deltas)
{
    Q_UNUSED(columns)
    if (deltas) {
        deltas->clear();
    }
    return 0;
}

TerminalHistoryType::TerminalHistoryType(int maxLines) : m_maxLines(std::max(1, maxLines))
{ }

bool TerminalHistoryType::isEnabled() const
{
    return true;
}

int TerminalHistoryType::maximumLineCount() const
{
    return m_maxLines;
}

void TerminalHistoryType::scroll(std::unique_ptr<Konsole::HistoryScroll> &old) const
{
    auto replacement = std::make_unique<TerminalHistoryScroll>(m_maxLines);
    if (!old) {
        old = std::move(replacement);
        return;
    }

    const int lines = std::min(old->getLines(), m_maxLines);
    const int firstLine = old->getLines() - lines;
    for (int line = firstLine; line < old->getLines(); ++line) {
        const int length = old->getLineLen(line);
        QVector<Konsole::Character> cells(length);
        if (length > 0) {
            old->getCells(line, 0, length, cells.data());
            replacement->addCells(cells.constData(), cells.size());
        }
        replacement->addLine(old->getLineProperty(line));
    }

    old = std::move(replacement);
}
} // namespace Qqk::Core
