// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/terminalmodel.h"

#include "core/ansidecoder.h"
#include "core/terminalhistory.h"

#include "Screen.h"
#include "ScreenWindow.h"
#include "Vt102Emulation.h"
#include "decoders/PlainTextDecoder.h"

#include <QTextStream>

#include <algorithm>

namespace Qqk::Core
{
TerminalModel::TerminalModel(QObject *parent) : QObject(parent)
{ }

TerminalModel::~TerminalModel() = default;

bool TerminalModel::reset(int columns, int rows, int historyLimit, QString *error)
{
    m_columns = std::clamp(columns, 2, 1000);
    m_rows = std::clamp(rows, 2, 1000);
    m_historyLimit = std::max(1, historyLimit);

    m_window = nullptr;
    m_emulation = std::make_unique<Konsole::Vt102Emulation>();

    if (!m_emulation->setCodec(QByteArrayLiteral("UTF-8"))) {
        if (error) {
            *error = QStringLiteral("terminal emulation does not support UTF-8");
        }
        m_emulation.reset();
        return false;
    }

    m_emulation->setHistory(TerminalHistoryType(m_historyLimit));
    m_emulation->setImageSize(m_rows, m_columns);
    m_window = m_emulation->createWindow();
    m_window->setWindowLines(m_rows);
    m_window->setTrackOutput(true);
    Q_EMIT contentChanged();
    return true;
}

void TerminalModel::setSize(int columns, int rows)
{
    m_columns = std::clamp(columns, 2, 1000);
    m_rows = std::clamp(rows, 2, 1000);
    if (m_emulation) {
        m_emulation->setImageSize(m_rows, m_columns);
        if (m_window) {
            m_window->setWindowLines(m_rows);
        }
        Q_EMIT contentChanged();
    }
}

void TerminalModel::receive(const QByteArray &data)
{
    if (m_emulation && !data.isEmpty()) {
        m_emulation->receiveData(data.constData(), static_cast<int>(data.size()));
        Q_EMIT contentChanged();
    }
}

void TerminalModel::reset()
{
    if (m_emulation) {
        m_emulation->reset();
        Q_EMIT contentChanged();
    }
}

QByteArray TerminalModel::canonicalSnapshot() const
{
    if (!m_emulation) {
        return {0x1b, 'c'};
    }

    Konsole::Screen *screen = m_emulation->currentScreen();
    if (!screen) {
        return {0x1b, 'c'};
    }

    const int totalLines = screen->getHistLines() + screen->getLines();
    const int columns = screen->getColumns();
    AnsiDecoder decoder;
    decoder.begin(nullptr);
    if (totalLines > 0 && columns > 0) {
        screen->writeToStream(&decoder, 0, totalLines * columns - 1, Konsole::Screen::PreserveLineBreaks);
    }
    decoder.end();

    QByteArray snapshot;
    snapshot.append("\x1b"
                    "c");
    if (m_emulation->terminalMode(MODE_AppScreen)) {
        snapshot.append("\x1b[?1049h");
    }
    snapshot.append(decoder.bytes());

    const auto appendMode
        = [&snapshot](int mode, const char *enabled, const char *disabled) { snapshot.append(mode ? enabled : disabled); };
    appendMode(m_emulation->terminalMode(MODE_Cursor), "\x1b[?25h", "\x1b[?25l");
    appendMode(m_emulation->terminalMode(MODE_AppCuKeys), "\x1b[?1h", "\x1b[?1l");
    appendMode(m_emulation->terminalMode(MODE_Origin), "\x1b[?6h", "\x1b[?6l");
    appendMode(m_emulation->terminalMode(MODE_Wrap), "\x1b[?7h", "\x1b[?7l");
    appendMode(m_emulation->terminalMode(MODE_Insert), "\x1b[4h", "\x1b[4l");
    appendMode(m_emulation->terminalMode(MODE_NewLine), "\x1b[20h", "\x1b[20l");
    appendMode(m_emulation->terminalMode(MODE_BracketedPaste), "\x1b[?2004h", "\x1b[?2004l");
    appendMode(m_emulation->terminalMode(MODE_Mouse1000), "\x1b[?1000h", "\x1b[?1000l");
    appendMode(m_emulation->terminalMode(MODE_Mouse1002), "\x1b[?1002h", "\x1b[?1002l");
    appendMode(m_emulation->terminalMode(MODE_Mouse1003), "\x1b[?1003h", "\x1b[?1003l");
    appendMode(m_emulation->terminalMode(MODE_Mouse1006), "\x1b[?1006h", "\x1b[?1006l");
    appendMode(m_emulation->terminalMode(MODE_Mouse1015), "\x1b[?1015h", "\x1b[?1015l");

    const int cursorRow = std::clamp(screen->getCursorY() + 1, 1, std::max(1, screen->getLines()));
    const int cursorColumn = std::clamp(screen->getCursorX() + 1, 1, std::max(1, screen->getColumns()));
    snapshot.append("\x1b[");
    snapshot.append(QByteArray::number(cursorRow));
    snapshot.append(';');
    snapshot.append(QByteArray::number(cursorColumn));
    snapshot.append('H');
    snapshot.append("\x1b[0m");
    return snapshot;
}

QString TerminalModel::plainText() const
{
    if (!m_emulation) {
        return {};
    }
    Konsole::Screen *current = m_emulation->currentScreen();
    if (!current) {
        return {};
    }

    QString text;
    QTextStream stream(&text);
    Konsole::PlainTextDecoder decoder;
    decoder.begin(&stream);
    const int totalLines = current->getHistLines() + current->getLines();
    const int columns = current->getColumns();
    if (totalLines > 0 && columns > 0) {
        current->writeToStream(&decoder, 0, totalLines * columns - 1, Konsole::Screen::PlainText);
    }
    decoder.end();
    stream.flush();
    return text;
}

Konsole::Screen *TerminalModel::screen() const
{
    return m_emulation ? m_emulation->currentScreen() : nullptr;
}

Konsole::ScreenWindow *TerminalModel::window() const
{
    return m_window;
}

QSize TerminalModel::size() const
{
    return QSize(m_columns, m_rows);
}

int TerminalModel::columns() const
{
    return m_columns;
}

int TerminalModel::rows() const
{
    return m_rows;
}

int TerminalModel::historyLines() const
{
    if (!m_emulation) {
        return 0;
    }
    return m_emulation->currentScreen()->getHistLines();
}

int TerminalModel::cursorColumn() const
{
    return m_emulation ? m_emulation->currentScreen()->getCursorX() : 0;
}

int TerminalModel::cursorRow() const
{
    return m_emulation ? m_emulation->currentScreen()->getCursorY() : 0;
}

bool TerminalModel::isAlternateScreen() const
{
    return m_emulation && m_emulation->isAlternateScreen();
}
} // namespace Qqk::Core
