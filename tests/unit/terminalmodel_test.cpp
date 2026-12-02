// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/terminalmodel.h"
#include "ScreenWindow.h"

#include <QTest>

class TerminalModelTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void rendersPlainText();
    void emitsSgrAndCursorInSnapshot();
    void replaysSnapshotIntoFreshModel();
    void retainsScrollback();
};

void TerminalModelTest::rendersPlainText()
{
    Qqk::Core::TerminalModel model;
    QString error;
    QVERIFY2(model.reset(80, 24, 100, &error), qPrintable(error));
    model.receive(QByteArrayLiteral("hello\r\nworld\r\n"));

    const QString text = model.plainText();
    QVERIFY(text.contains(QStringLiteral("hello")));
    QVERIFY(text.contains(QStringLiteral("world")));
    QCOMPARE(model.window()->windowLines(), 24);
}

void TerminalModelTest::emitsSgrAndCursorInSnapshot()
{
    Qqk::Core::TerminalModel model;
    QString error;
    QVERIFY2(model.reset(40, 10, 100, &error), qPrintable(error));
    model.receive(QByteArrayLiteral("\x1b[31mred\x1b[0m done"));

    const QByteArray snapshot = model.canonicalSnapshot();
    QVERIFY(snapshot.startsWith("\x1b"
                                "c"));
    QVERIFY(snapshot.contains("\x1b["));
    QVERIFY(snapshot.contains("red"));
    QVERIFY(snapshot.endsWith("\x1b[0m"));
}

void TerminalModelTest::replaysSnapshotIntoFreshModel()
{
    Qqk::Core::TerminalModel first;
    QString error;
    QVERIFY2(first.reset(40, 8, 100, &error), qPrintable(error));
    first.receive(QByteArrayLiteral("first line\r\nsecond line\r\n\x1b[32mgreen\x1b[0m\r\n"));

    Qqk::Core::TerminalModel second;
    QVERIFY2(second.reset(40, 8, 100, &error), qPrintable(error));
    second.receive(first.canonicalSnapshot());

    const QString text = second.plainText();
    QVERIFY(text.contains(QStringLiteral("first line")));
    QVERIFY(text.contains(QStringLiteral("second line")));
    QVERIFY(text.contains(QStringLiteral("green")));
}

void TerminalModelTest::retainsScrollback()
{
    Qqk::Core::TerminalModel model;
    QString error;
    QVERIFY2(model.reset(20, 4, 100, &error), qPrintable(error));

    for (int line = 0; line < 12; ++line) {
        model.receive(QByteArrayLiteral("line-") + QByteArray::number(line) + QByteArrayLiteral("\r\n"));
    }

    QVERIFY(model.historyLines() > 0);
    const QString text = model.plainText();
    QVERIFY(text.contains(QStringLiteral("line-0")));
    QVERIFY(text.contains(QStringLiteral("line-11")));
}

QTEST_GUILESS_MAIN(TerminalModelTest)

#include "terminalmodel_test.moc"
