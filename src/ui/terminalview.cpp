// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "ui/terminalview.h"

#include "ui/keyboardlayout.h"

#include "core/terminalmodel.h"

#include "Screen.h"
#include "ScreenWindow.h"
#include "characters/Character.h"
#include "characters/ExtendedCharTable.h"
#include "colorscheme/ColorScheme.h"
#include "keyboardtranslator/KeyboardTranslator.h"
#include "Vt102Emulation.h"

#include <QApplication>
#include <QClipboard>
#include <QFocusEvent>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QKeySequence>
#include <QPainter>
#include <QWheelEvent>

#include <algorithm>

namespace Qqk::Ui
{
namespace
{
} // namespace

TerminalView::TerminalView(QWidget *parent) : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAutoFillBackground(false);
    setCursor(Qt::IBeamCursor);

    m_font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    m_font.setPointSize(11);
    m_font.setStyleHint(QFont::Monospace);
    setFont(m_font);

    m_colorScheme = ColorSchemeStore::instance().defaultScheme();
    m_keyTranslator = KeyboardLayoutStore::instance().defaultTranslator();
    updateCellMetrics();
}

TerminalView::~TerminalView() = default;

void TerminalView::setModel(Qqk::Core::TerminalModel *model)
{
    if (m_model) {
        disconnect(m_model, nullptr, this, nullptr);
    }

    m_model = model;
    if (m_model) {
        connect(m_model, &Qqk::Core::TerminalModel::contentChanged, this, qOverload<>(&TerminalView::update));
        m_columns = m_model->columns();
        m_rows = m_model->rows();
    }
    update();
}

Qqk::Core::TerminalModel *TerminalView::model() const
{
    return m_model;
}

QSize TerminalView::sizeHint() const
{
    return QSize(static_cast<int>(m_columns * m_cellWidth) + 8, static_cast<int>(m_rows * m_cellHeight) + 8);
}

QSize TerminalView::gridSize() const
{
    return QSize(m_columns, m_rows);
}

void TerminalView::setColorScheme(const Qqk::Ui::ColorSchemeData &scheme)
{
    m_colorScheme = scheme;
    update();
}

void TerminalView::setKeyboardLayout(const QString &name)
{
    m_keyTranslator = KeyboardLayoutStore::instance().translator(name);
}

QString TerminalView::selectedText() const
{
    if (!m_model || !m_model->window()) {
        return {};
    }
    return m_model->window()->selectedText(Konsole::Screen::PlainText | Konsole::Screen::PreserveLineBreaks);
}

void TerminalView::copySelection()
{
    const QString text = selectedText();
    if (!text.isEmpty()) {
        QApplication::clipboard()->setText(text);
    }
}

bool TerminalView::findNext(const QString &text, bool backwards)
{
    if (text.isEmpty() || !m_model || !m_model->window()) {
        return false;
    }

    const QStringList lines = m_model->plainText().split(QLatin1Char('\n'));
    if (lines.isEmpty()) {
        return false;
    }

    const int total = lines.size();
    int start = std::clamp(m_model->window()->currentLine(), 0, total - 1);
    if (m_model->screen() && m_model->screen()->hasSelection()) {
        start = (start + (backwards ? -1 : 1) + total) % total;
    }
    for (int offset = 0; offset < total; ++offset) {
        const int line = backwards ? (start - offset + total) % total : (start + offset) % total;
        const int column = lines.at(line).indexOf(text, 0, Qt::CaseInsensitive);
        if (column < 0) {
            continue;
        }

        m_model->window()->scrollTo(std::max(0, line - m_model->window()->windowLines() / 2));
        const int relativeLine = std::max(0, line - m_model->window()->currentLine());
        m_model->window()->setSelectionStart(column, relativeLine, false);
        m_model->window()->setSelectionEnd(column + text.size() - 1, relativeLine, true);
        update();
        return true;
    }
    return false;
}

void TerminalView::updateCellMetrics()
{
    const QFontMetricsF metrics(m_font);
    m_cellWidth = std::max<qreal>(1.0, metrics.horizontalAdvance(QLatin1Char('M')));
    m_cellHeight = std::max<qreal>(1.0, metrics.height());
}

void TerminalView::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.fillRect(rect(), m_colorScheme.background);

    if (!m_model || !m_model->window()) {
        return;
    }

    Konsole::ScreenWindow *window = m_model->window();
    const Konsole::Character *cells = window->getImage();
    const int columns = window->windowColumns();
    const int rows = window->windowLines();
    if (!cells || columns <= 0 || rows <= 0) {
        return;
    }

    QFont boldFont = m_font;
    boldFont.setBold(true);
    QFont italicFont = m_font;
    italicFont.setItalic(true);

    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const Konsole::Character &cell = cells[row * columns + column];
            if (cell.isRightHalfOfDoubleWide()) {
                continue;
            }

            QColor foreground = cell.foregroundColor.isValid() && cell.foregroundColor.colorSpace() != COLOR_SPACE_DEFAULT
                                    ? cell.foregroundColor.color(m_colorScheme.table.data())
                                    : m_colorScheme.foreground;
            QColor background = cell.backgroundColor.isValid() && cell.backgroundColor.colorSpace() != COLOR_SPACE_DEFAULT
                                    ? cell.backgroundColor.color(m_colorScheme.table.data())
                                    : m_colorScheme.background;

            if (cell.rendition.f.reverse != 0 || window->isSelected(column, row)) {
                std::swap(foreground, background);
            }

            const QRectF cellRect(column * m_cellWidth, row * m_cellHeight, m_cellWidth, m_cellHeight);
            if (background != m_colorScheme.background) {
                painter.fillRect(cellRect, background);
            }

            QString text;
            if (cell.rendition.f.extended != 0) {
                ushort length = 0;
                const char32_t *extended = Konsole::ExtendedCharTable::instance.lookupExtendedChar(cell.character, length);
                if (extended && length > 0) {
                    text = QString::fromUcs4(extended, length);
                }
            } else if (cell.character != 0 && !QChar::isSpace(static_cast<char32_t>(cell.character))) {
                text = QString::fromUcs4(&cell.character, 1);
            }

            if (text.isEmpty()) {
                continue;
            }

            painter.setFont(cell.rendition.f.bold != 0 ? boldFont : (cell.rendition.f.italic != 0 ? italicFont : m_font));
            painter.setPen(foreground);
            painter.drawText(cellRect, Qt::AlignLeft | Qt::AlignVCenter, text);
        }
    }

    Konsole::Screen *screen = m_model->screen();
    if (screen && window->atEndOfOutput()) {
        const int cursorX = screen->getCursorX();
        const int cursorY = screen->getCursorY();
        if (cursorX >= 0 && cursorX < columns && cursorY >= 0 && cursorY < rows) {
            const QRectF cursorRect(cursorX * m_cellWidth, cursorY * m_cellHeight, m_cellWidth, m_cellHeight);
            QColor cursorColor = m_colorScheme.foreground;
            cursorColor.setAlpha(190);
            painter.fillRect(cursorRect, cursorColor);
        }
    }
}

void TerminalView::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    notifySize();
}

void TerminalView::notifySize()
{
    const int columns = std::max(2, static_cast<int>(width() / m_cellWidth));
    const int rows = std::max(2, static_cast<int>(height() / m_cellHeight));
    if (columns == m_columns && rows == m_rows) {
        return;
    }

    m_columns = columns;
    m_rows = rows;
    Q_EMIT sizeChanged(QSize(columns, rows));
}

QPoint TerminalView::cellAt(const QPoint &position) const
{
    return QPoint(std::clamp(static_cast<int>(position.x() / m_cellWidth), 0, std::max(0, m_columns - 1)),
                  std::clamp(static_cast<int>(position.y() / m_cellHeight), 0, std::max(0, m_rows - 1)));
}

void TerminalView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_model && m_model->window()) {
        setFocus();
        m_selecting = true;
        const QPoint cell = cellAt(event->position().toPoint());
        m_model->window()->setSelectionStart(cell.x(), cell.y(), false);
        m_model->window()->setSelectionEnd(cell.x(), cell.y(), true);
        update();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void TerminalView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_selecting && m_model && m_model->window()) {
        const QPoint cell = cellAt(event->position().toPoint());
        m_model->window()->setSelectionEnd(cell.x(), cell.y(), true);
        update();
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void TerminalView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_selecting && event->button() == Qt::LeftButton) {
        m_selecting = false;
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void TerminalView::keyPressEvent(QKeyEvent *event)
{
    if (event->matches(QKeySequence::Paste)) {
        const QString text = QApplication::clipboard()->text();
        if (!text.isEmpty()) {
            Q_EMIT inputReceived(text.toUtf8());
        }
        event->accept();
        return;
    }

    const QByteArray bytes = encodeKey(event);
    if (!bytes.isEmpty()) {
        Q_EMIT inputReceived(bytes);
        event->accept();
        return;
    }

    QWidget::keyPressEvent(event);
}

QByteArray TerminalView::encodeKey(QKeyEvent *event) const
{
    const int key = event->key();
    const Qt::KeyboardModifiers modifiers = event->modifiers();
    const bool control = modifiers.testFlag(Qt::ControlModifier);
    const bool alt = modifiers.testFlag(Qt::AltModifier);

    if (m_keyTranslator && m_model && m_model->screen()) {
        Konsole::KeyboardTranslator::States states = Konsole::KeyboardTranslator::NoState;
        Konsole::Screen *screen = m_model->screen();
        if (screen->getMode(MODE_AppCuKeys)) {
            states |= Konsole::KeyboardTranslator::CursorKeysState;
        }
        if (screen->getMode(MODE_AppKeyPad)) {
            states |= Konsole::KeyboardTranslator::ApplicationKeypadState;
        }
        if (screen->getMode(MODE_Ansi)) {
            states |= Konsole::KeyboardTranslator::AnsiState;
        }
        if (screen->getMode(MODE_NewLine)) {
            states |= Konsole::KeyboardTranslator::NewLineState;
        }
        if (m_model->isAlternateScreen()) {
            states |= Konsole::KeyboardTranslator::AlternateScreenState;
        }

        const Konsole::KeyboardTranslator::Entry entry = m_keyTranslator->findEntry(key, modifiers, states);
        if (!entry.isNull()) {
            const QByteArray translated = entry.text(true, modifiers);
            if (!translated.isEmpty()
                && (entry.command() == Konsole::KeyboardTranslator::NoCommand
                    || entry.command() == Konsole::KeyboardTranslator::SendCommand)) {
                return translated;
            }
        }
    }

    QByteArray bytes;
    switch (key) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        bytes = QByteArrayLiteral("\r");
        break;
    case Qt::Key_Backspace:
        bytes = QByteArrayLiteral("\x7f");
        break;
    case Qt::Key_Tab:
        bytes = modifiers.testFlag(Qt::ShiftModifier) ? QByteArrayLiteral("\x1b[Z") : QByteArrayLiteral("\t");
        break;
    case Qt::Key_Escape:
        bytes = QByteArrayLiteral("\x1b");
        break;
    case Qt::Key_Up:
        bytes = QByteArrayLiteral("\x1b[A");
        break;
    case Qt::Key_Down:
        bytes = QByteArrayLiteral("\x1b[B");
        break;
    case Qt::Key_Right:
        bytes = QByteArrayLiteral("\x1b[C");
        break;
    case Qt::Key_Left:
        bytes = QByteArrayLiteral("\x1b[D");
        break;
    case Qt::Key_Home:
        bytes = QByteArrayLiteral("\x1b[H");
        break;
    case Qt::Key_End:
        bytes = QByteArrayLiteral("\x1b[F");
        break;
    case Qt::Key_Delete:
        bytes = QByteArrayLiteral("\x1b[3~");
        break;
    case Qt::Key_PageUp:
        bytes = QByteArrayLiteral("\x1b[5~");
        break;
    case Qt::Key_PageDown:
        bytes = QByteArrayLiteral("\x1b[6~");
        break;
    default:
        break;
    }

    if (bytes.isEmpty() && control && key >= Qt::Key_A && key <= Qt::Key_Z) {
        bytes.append(static_cast<char>(key - Qt::Key_A + 1));
    }

    if (bytes.isEmpty() && !event->text().isEmpty() && !event->text().at(0).isNull() && event->text().at(0).isPrint()) {
        bytes = event->text().toUtf8();
    }

    if (!bytes.isEmpty() && alt) {
        bytes.prepend('\x1b');
    }
    return bytes;
}

void TerminalView::wheelEvent(QWheelEvent *event)
{
    if (!m_model || !m_model->window()) {
        QWidget::wheelEvent(event);
        return;
    }

    const int lines = event->angleDelta().y() / 120 * 3;
    if (lines != 0) {
        m_model->window()->scrollBy(Konsole::ScreenWindow::ScrollLines, -lines, false);
        update();
        event->accept();
        return;
    }
    QWidget::wheelEvent(event);
}

void TerminalView::focusInEvent(QFocusEvent *event)
{
    QWidget::focusInEvent(event);
    Q_EMIT focused();
    update();
}
} // namespace Qqk::Ui
