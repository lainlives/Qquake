// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/ids.h"

#include <QSet>
#include <QTest>

class IdTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void generatesValidUlids();
    void rejectsInvalidUlids();
};

void IdTest::generatesValidUlids()
{
    QSet<QString> seen;
    for (int index = 0; index < 100; ++index) {
        const QString ulid = Qqk::Core::makeUlid();
        QCOMPARE(ulid.size(), 26);
        QVERIFY2(Qqk::Core::isValidUlid(ulid), qPrintable(ulid));
        QVERIFY2(!seen.contains(ulid), qPrintable(ulid));
        seen.insert(ulid);
    }
}

void IdTest::rejectsInvalidUlids()
{
    QVERIFY(!Qqk::Core::isValidUlid(QString()));
    QVERIFY(!Qqk::Core::isValidUlid(QStringLiteral("too-short")));
    QVERIFY(!Qqk::Core::isValidUlid(QStringLiteral("81J8Z4Q9T7Y8V6K5M4N3P2R1S0")));
    QVERIFY(!Qqk::Core::isValidUlid(QStringLiteral("01J8Z4Q9T7Y8V6K5M4N3P2R1S!")));
    QVERIFY(Qqk::Core::isValidUlid(QStringLiteral("01J8Z4Q9T7Y8V6K5M4N3P2R1S0")));
}

QTEST_GUILESS_MAIN(IdTest)

#include "ids_test.moc"
