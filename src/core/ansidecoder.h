// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "decoders/TerminalCharacterDecoder.h"

#include <QByteArray>
#include <QString>

namespace Qqk::Core
{
/**
 * Converts Konsole character rows into a canonical ANSI SGR stream. It is used
 * by the daemon's snapshot encoder and by terminal-state tests.
 */
class AnsiDecoder : public Konsole::TerminalCharacterDecoder
{
public:
    void begin(QTextStream *output) override;
    void end() override;
    void decodeLine(const Konsole::Character *characters, int count, Konsole::LineProperty properties) override;

    QByteArray bytes() const;

private:
    QString sgrFor(const Konsole::Character &character) const;
    QString colorParameter(const Konsole::CharacterColor &color, bool foreground) const;

    QByteArray m_output;
    QString m_lastSgr;
};
} // namespace Qqk::Core
