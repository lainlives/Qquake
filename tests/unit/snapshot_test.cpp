// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/snapshot.h"

#include <QTest>

class SnapshotTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void preservesSgrAndText();
    void stripsBells();
    void stripsOscWithBel();
    void stripsOscWithStringTerminator();
    void dropsIncompleteOsc();
};

void SnapshotTest::preservesSgrAndText()
{
    const QByteArray input = QByteArrayLiteral("hello \x1b[31mred\x1b[0m");
    QCOMPARE(Qqk::Core::sanitizeSnapshot(input), input);
}

void SnapshotTest::stripsBells()
{
    QCOMPARE(Qqk::Core::sanitizeSnapshot(QByteArrayLiteral("a\ab\a")), QByteArrayLiteral("ab"));
}

void SnapshotTest::stripsOscWithBel()
{
    QCOMPARE(Qqk::Core::sanitizeSnapshot(QByteArrayLiteral("a\x1b]52;c;Zm9v\ab")), QByteArrayLiteral("ab"));
}

void SnapshotTest::stripsOscWithStringTerminator()
{
    QCOMPARE(Qqk::Core::sanitizeSnapshot(QByteArrayLiteral("a\x1b]9;notice\x1b\\b")), QByteArrayLiteral("ab"));
}

void SnapshotTest::dropsIncompleteOsc()
{
    QCOMPARE(Qqk::Core::sanitizeSnapshot(QByteArrayLiteral("a\x1b]0;unfinished")), QByteArrayLiteral("a"));
}

QTEST_GUILESS_MAIN(SnapshotTest)

#include "snapshot_test.moc"
