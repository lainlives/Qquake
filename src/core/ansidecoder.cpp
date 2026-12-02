// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/ansidecoder.h"

#include "characters/ExtendedCharTable.h"

#include <QStringList>

namespace Qqk::Core
{
void AnsiDecoder::begin(QTextStream *output)
{
    Q_UNUSED(output)
    m_output.clear();
    m_lastSgr.clear();
}

void AnsiDecoder::end()
{
    m_output.append("\x1b[0m");
}

void AnsiDecoder::decodeLine(const Konsole::Character *characters, int count, Konsole::LineProperty properties)
{
    if (!characters || count <= 0) {
        if (properties.flags.f.wrapped == 0) {
            m_output.append("\r\n");
        }
        return;
    }

    for (int index = 0; index < count; ++index) {
        const Konsole::Character &character = characters[index];

        if (!character.rendition.f.extended && character.character == '\n') {
            continue;
        }
        if (character.isRightHalfOfDoubleWide()) {
            continue;
        }

        const QString sgr = sgrFor(character);
        if (sgr != m_lastSgr) {
            m_output.append("\x1b[");
            m_output.append(sgr.toLatin1());
            m_output.append('m');
            m_lastSgr = sgr;
        }

        if (character.rendition.f.extended) {
            ushort length = 0;
            const char32_t *extended = Konsole::ExtendedCharTable::instance.lookupExtendedChar(character.character, length);
            if (extended && length > 0) {
                m_output.append(QString::fromUcs4(extended, length).toUtf8());
            }
        } else if (character.character != 0) {
            m_output.append(QString::fromUcs4(&character.character, 1).toUtf8());
        }
    }

    if (properties.flags.f.wrapped == 0) {
        m_output.append("\r\n");
    }
}

QByteArray AnsiDecoder::bytes() const
{
    return m_output;
}

QString AnsiDecoder::sgrFor(const Konsole::Character &character) const
{
    QStringList parameters;
    parameters.append(QStringLiteral("0"));

    if (character.rendition.f.bold != 0) {
        parameters.append(QStringLiteral("1"));
    }
    if (character.rendition.f.faint != 0) {
        parameters.append(QStringLiteral("2"));
    }
    if (character.rendition.f.italic != 0) {
        parameters.append(QStringLiteral("3"));
    }
    if (character.rendition.f.underline != 0) {
        parameters.append(QStringLiteral("4"));
    }
    if (character.rendition.f.blink != 0) {
        parameters.append(QStringLiteral("5"));
    }
    if (character.rendition.f.reverse != 0) {
        parameters.append(QStringLiteral("7"));
    }
    if (character.rendition.f.conceal != 0) {
        parameters.append(QStringLiteral("8"));
    }
    if (character.rendition.f.strikeout != 0) {
        parameters.append(QStringLiteral("9"));
    }
    if (character.rendition.f.overline != 0) {
        parameters.append(QStringLiteral("53"));
    }

    parameters.append(colorParameter(character.foregroundColor, true));
    parameters.append(colorParameter(character.backgroundColor, false));
    return parameters.join(QLatin1Char(';'));
}

QString AnsiDecoder::colorParameter(const Konsole::CharacterColor &color, bool foreground) const
{
    if (!color.isValid()) {
        return foreground ? QStringLiteral("39") : QStringLiteral("49");
    }

    int u = 0;
    int v = 0;
    int w = 0;
    color.termColor(&u, &v, &w);

    switch (color.colorSpace()) {
    case COLOR_SPACE_DEFAULT:
        return foreground ? QStringLiteral("39") : QStringLiteral("49");
    case COLOR_SPACE_SYSTEM: {
        const int base = foreground ? 30 : 40;
        const int brightOffset = (v == 1) ? 60 : 0;
        return QString::number(base + brightOffset + u);
    }
    case COLOR_SPACE_256:
        return QStringLiteral("%1;5;%2").arg(foreground ? 38 : 48).arg(u);
    case COLOR_SPACE_RGB:
        return QStringLiteral("%1;2;%2;%3;%4").arg(foreground ? 38 : 48).arg(u).arg(v).arg(w);
    default:
        return foreground ? QStringLiteral("39") : QStringLiteral("49");
    }
}
} // namespace Qqk::Core
