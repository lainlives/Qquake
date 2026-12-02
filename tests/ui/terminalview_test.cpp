// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/terminalmodel.h"
#include "ScreenWindow.h"
#include "ui/terminalview.h"

#include <QApplication>
#include <QClipboard>
#include <QSignalSpy>
#include <QTest>

class TerminalViewTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void paintsAndEmitsInput();
};

void TerminalViewTest::paintsAndEmitsInput()
{
    Qqk::Core::TerminalModel model;
    QString error;
    QVERIFY2(model.reset(40, 10, 100, &error), qPrintable(error));
    model.receive(QByteArrayLiteral("hello from qquake"));

    Qqk::Ui::TerminalView view;
    view.setModel(&model);
    view.resize(520, 240);
    view.show();
    QTest::qWait(50);

    const QPixmap pixmap = view.grab();
    QVERIFY(!pixmap.isNull());
    QVERIFY(pixmap.width() > 0 && pixmap.height() > 0);

    QSignalSpy inputSpy(&view, &Qqk::Ui::TerminalView::inputReceived);
    view.setFocus();
    QTest::keyClick(&view, Qt::Key_A);
    QVERIFY(!inputSpy.isEmpty());
    QCOMPARE(inputSpy.at(0).at(0).toByteArray(), QByteArrayLiteral("a"));

    QTest::keyClick(&view, Qt::Key_Return);
    QVERIFY(inputSpy.size() >= 2);
    QCOMPARE(inputSpy.at(1).at(0).toByteArray(), QByteArrayLiteral("\r"));

    model.window()->setSelectionStart(0, 0, false);
    model.window()->setSelectionEnd(5, 0, true);
    QApplication::clipboard()->clear();
    view.copySelection();
    QVERIFY(QApplication::clipboard()->text().contains(QStringLiteral("hello")));

    QVERIFY(view.findNext(QStringLiteral("qquake")));
    QVERIFY(view.selectedText().contains(QStringLiteral("qquake")));
}

QTEST_MAIN(TerminalViewTest)

#include "terminalview_test.moc"
