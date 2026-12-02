// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "ui/colorscheme.h"
#include "ui/keyboardlayout.h"

#include "KeyboardTranslator.h"

#include <QTest>

class ThemeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void loadsBundledSchemes();
    void loadsBundledKeyboardLayout();
};

void ThemeTest::loadsBundledSchemes()
{
    const QStringList names = Qqk::Ui::ColorSchemeStore::instance().names();
    QVERIFY2(names.contains(QStringLiteral("QquakeDark")), qPrintable(names.join(QStringLiteral(","))));

    Qqk::Ui::ColorSchemeData scheme;
    QVERIFY(Qqk::Ui::ColorSchemeStore::instance().scheme(QStringLiteral("QquakeDark"), &scheme));
    QVERIFY(scheme.background.isValid());
    QVERIFY(scheme.foreground.isValid());
    QVERIFY(scheme.background != scheme.foreground);
}

void ThemeTest::loadsBundledKeyboardLayout()
{
    const QStringList names = Qqk::Ui::KeyboardLayoutStore::instance().names();
    QVERIFY2(names.contains(QStringLiteral("default")), qPrintable(names.join(QStringLiteral(","))));

    const Konsole::KeyboardTranslator *translator = Qqk::Ui::KeyboardLayoutStore::instance().defaultTranslator();
    QVERIFY(translator);
    const auto entry = translator->findEntry(Qt::Key_Escape, Qt::NoModifier, Konsole::KeyboardTranslator::NoState);
    QVERIFY(!entry.isNull());
    QCOMPARE(entry.text(), QByteArrayLiteral("\x1b"));
}

QTEST_GUILESS_MAIN(ThemeTest)

#include "theme_test.moc"
