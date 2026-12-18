/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "quickaddtest.h"
#include "../quickadd.h"

#include <QTest>

QTEST_GUILESS_MAIN(QuickAddTest)

void QuickAddTest::testParse_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("title");
    QTest::addColumn<int>("dayOffset"); // from the panel's day; -1: today, -2: tomorrow
    QTest::addColumn<QString>("time"); // "" for none

    QTest::newRow("plain") << QStringLiteral("Buy bread") << QStringLiteral("Buy bread") << 0 << QString();
    QTest::newRow("24h") << QStringLiteral("Зустріч з лікарем 14:30") << QStringLiteral("Зустріч з лікарем") << 0 << QStringLiteral("14:30");
    QTest::newRow("dot") << QStringLiteral("Дзвінок 9.15") << QStringLiteral("Дзвінок") << 0 << QStringLiteral("09:15");
    QTest::newRow("pm") << QStringLiteral("Call Anna 2:30 pm") << QStringLiteral("Call Anna") << 0 << QStringLiteral("14:30");
    QTest::newRow("9am first") << QStringLiteral("9am standup") << QStringLiteral("standup") << 0 << QStringLiteral("09:00");
    QTest::newRow("12am") << QStringLiteral("Backup 12am") << QStringLiteral("Backup") << 0 << QStringLiteral("00:00");
    QTest::newRow("at hour") << QStringLiteral("Lunch at 13") << QStringLiteral("Lunch") << 0 << QStringLiteral("13:00");
    QTest::newRow("о hour") << QStringLiteral("Обід о 13") << QStringLiteral("Обід") << 0 << QStringLiteral("13:00");
    QTest::newRow("tomorrow") << QStringLiteral("Звіт завтра") << QStringLiteral("Звіт") << -2 << QString();
    QTest::newRow("tomorrow time") << QStringLiteral("tomorrow 10:00 dentist") << QStringLiteral("dentist") << -2 << QStringLiteral("10:00");
    QTest::newRow("day after") << QStringLiteral("Оплатити післязавтра") << QStringLiteral("Оплатити") << -3 << QString();
    QTest::newRow("today") << QStringLiteral("Today: send invoice") << QStringLiteral("send invoice") << -1 << QString();
    QTest::newRow("version kept") << QStringLiteral("Release 2.10.1") << QStringLiteral("Release 2.10.1") << 0 << QString();
    QTest::newRow("bad time kept") << QStringLiteral("Room 25:70") << QStringLiteral("Room 25:70") << 0 << QString();
    QTest::newRow("word inside") << QStringLiteral("Завтрак") << QStringLiteral("Завтрак") << 0 << QString();
    QTest::newRow("number kept") << QStringLiteral("Buy 3 apples") << QStringLiteral("Buy 3 apples") << 0 << QString();
    QTest::newRow("only time") << QStringLiteral("14:00") << QString() << 0 << QStringLiteral("14:00");
}

void QuickAddTest::testParse()
{
    QFETCH(QString, text);
    QFETCH(QString, title);
    QFETCH(int, dayOffset);
    QFETCH(QString, time);

    const QDate day(2026, 12, 15);
    const auto parsed = QuickAdd::parse(text, day);
    QCOMPARE(parsed.title, title);
    const QDate expected = dayOffset >= 0 ? day.addDays(dayOffset) : QDate::currentDate().addDays(-dayOffset - 1);
    QCOMPARE(parsed.date, expected);
    QCOMPARE(parsed.time.isValid() ? parsed.time.toString(QStringLiteral("HH:mm")) : QString(), time);
}

#include "moc_quickaddtest.cpp"
