// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QColor>
#include <QString>
#include <QWidget>

#include "ScreenWindow.h"

namespace Konsole
{
class TerminalColor
{
public:
    void setCursorColor(const QColor &)
    {
    }
};

class TerminalFonts
{
public:
    int fontWidth() const
    {
        return 1;
    }
    int fontHeight() const
    {
        return 1;
    }
};

class ScreenWindow;
class SessionController;

/**
 * Headless compatibility surface for Konsole classes that reference the
 * widget layer. Qquake never instantiates this in the daemon; it exists so the
 * terminal core can compile and so null-display paths are explicit.
 */
class TerminalDisplay : public QWidget
{
public:
    TerminalColor *terminalColor()
    {
        static TerminalColor color;
        return &color;
    }

    TerminalFonts *terminalFont()
    {
        static TerminalFonts fonts;
        return &fonts;
    }

    bool hasFocus() const
    {
        return false;
    }

    void notificationClicked(const QString &)
    {
    }

    void resetCursor()
    {
    }

    template<typename T>
    void setPointerShape(const T &)
    {
    }

    void removeLines(int)
    {
    }

    bool getReadOnly() const
    {
        return false;
    }

    bool semanticUpDown() const
    {
        return false;
    }

    ScreenWindow *screenWindow() const
    {
        return nullptr;
    }

    void scrollScreenWindow(ScreenWindow::RelativeScrollMode, int)
    {
    }

    SessionController *sessionController() const
    {
        return nullptr;
    }
};
} // namespace Konsole
