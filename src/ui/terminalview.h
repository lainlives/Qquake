// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QByteArray>
#include <QFont>
#include <QSize>
#include <QWidget>

namespace Qqk::Core
{
class TerminalModel;
}

namespace Qqk::Ui
{
/**
 * Minimal Konsole-screen renderer for the M2 desktop client. It paints the
 * client-side TerminalModel using QPainter, so Qquake does not need Konsole's
 * full session/widget stack to display a terminal.
 */
class TerminalView : public QWidget
{
    Q_OBJECT

public:
    explicit TerminalView(QWidget *parent = nullptr);
    ~TerminalView() override;

    void setModel(Qqk::Core::TerminalModel *model);
    Qqk::Core::TerminalModel *model() const;

    QSize sizeHint() const override;

Q_SIGNALS:
    void inputReceived(const QByteArray &data);
    void sizeChanged(const QSize &size);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;

private:
    void updateCellMetrics();
    QByteArray encodeKey(QKeyEvent *event) const;
    void notifySize();

    Qqk::Core::TerminalModel *m_model = nullptr;
    QFont m_font;
    qreal m_cellWidth = 1;
    qreal m_cellHeight = 1;
    int m_columns = 80;
    int m_rows = 24;
};
} // namespace Qqk::Ui
