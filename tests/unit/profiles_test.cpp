// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "core/profiles.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class ProfileTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void loadsBuiltInAndFileProfiles();

private:
    QTemporaryDir m_dataHome;
};

void ProfileTest::initTestCase()
{
    QVERIFY(m_dataHome.isValid());
    QVERIFY(QDir().mkpath(m_dataHome.filePath(QStringLiteral("qqk/profiles"))));

    QFile profile(m_dataHome.filePath(QStringLiteral("qqk/profiles/Work.profile")));
    QVERIFY(profile.open(QIODevice::WriteOnly | QIODevice::Text));
    profile.write("[General]\n"
                  "Name=Work\n"
                  "Command=/bin/sh -c 'printf profile-ok'\n"
                  "Directory=/tmp\n"
                  "Environment=FOO=bar,TERM=xterm-256color\n");
    profile.close();

    qputenv("XDG_DATA_HOME", m_dataHome.path().toUtf8());
}

void ProfileTest::loadsBuiltInAndFileProfiles()
{
    const QStringList names = Qqk::Core::profileNames();
    QVERIFY(names.contains(QStringLiteral("default")));
    QVERIFY2(names.contains(QStringLiteral("Work")), qPrintable(names.join(QStringLiteral(","))));

    Qqk::Core::SessionProfile builtIn;
    QVERIFY(Qqk::Core::loadProfile(QStringLiteral("default"), &builtIn));
    QVERIFY(!builtIn.program.isEmpty());

    Qqk::Core::SessionProfile work;
    QString error;
    QVERIFY2(Qqk::Core::loadProfile(QStringLiteral("Work"), &work, &error), qPrintable(error));
    QCOMPARE(work.program, QStringLiteral("/bin/sh"));
    QCOMPARE(work.arguments, QStringList({QStringLiteral("-c"), QStringLiteral("printf profile-ok")}));
    QCOMPARE(work.workingDirectory, QStringLiteral("/tmp"));
    QVERIFY(work.environment.contains(QStringLiteral("FOO=bar")));
}

QTEST_GUILESS_MAIN(ProfileTest)

#include "profiles_test.moc"
