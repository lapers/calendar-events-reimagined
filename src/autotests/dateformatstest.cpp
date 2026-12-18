/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "dateformatstest.h"
#include "dateformats.h"

#include <QTest>

namespace
{
const QLocale english(QLocale::English, QLocale::UnitedKingdom);
const QDate overdue(2025, 12, 13);
const QDate thisYear(2026, 12, 13);
}

void DateFormatsTest::shortDates_data()
{
    QTest::addColumn<QString>("setting");
    QTest::addColumn<QString>("thisYear");
    QTest::addColumn<QString>("otherYear");

    QTest::newRow("day month name") << QStringLiteral("d MMM") << QStringLiteral("13 Dec") << QStringLiteral("13 Dec 2025");
    QTest::newRow("month name day") << QStringLiteral("MMM d") << QStringLiteral("Dec 13") << QStringLiteral("Dec 13, 2025");
    QTest::newRow("dots") << QStringLiteral("dd.MM") << QStringLiteral("13.12") << QStringLiteral("13.12.2025");
    QTest::newRow("day/month") << QStringLiteral("dd/MM") << QStringLiteral("13/12") << QStringLiteral("13/12/2025");
    QTest::newRow("month/day") << QStringLiteral("MM/dd") << QStringLiteral("12/13") << QStringLiteral("12/13/2025");
    // The year only when it is not this year, also for formats that have one.
    QTest::newRow("iso") << QStringLiteral("yyyy-MM-dd") << QStringLiteral("12-13") << QStringLiteral("2025-12-13");
    QTest::newRow("custom") << QStringLiteral("ddd d.M") << QStringLiteral("Sun 13.12") << QStringLiteral("Sat 13.12 2025");
    QTest::newRow("custom with year") << QStringLiteral("d.M.yy") << QStringLiteral("13.12") << QStringLiteral("13.12.25");
    QTest::newRow("year in the middle") << QStringLiteral("d yyyy MMM") << QStringLiteral("13 Dec") << QStringLiteral("13 2025 Dec");
}

void DateFormatsTest::shortDates()
{
    QFETCH(QString, setting);
    QFETCH(QString, thisYear);
    QFETCH(QString, otherYear);
    QCOMPARE(english.toString(::thisYear, DateFormats::shortFormat(setting, english, false)), thisYear);
    QCOMPARE(english.toString(overdue, DateFormats::shortFormat(setting, english, true)), otherYear);
}

void DateFormatsTest::systemFollowsTheLocale()
{
    const QLocale us(QLocale::English, QLocale::UnitedStates);
    QCOMPARE(us.toString(thisYear, DateFormats::shortFormat(QString(), us, false)), QStringLiteral("12/13"));
    QVERIFY(DateFormats::monthFirst(QString(), us));
    const QLocale uk(QLocale::Ukrainian, QLocale::Ukraine);
    QCOMPARE(uk.toString(thisYear, DateFormats::shortFormat(QString(), uk, false)), QStringLiteral("13.12"));
    QVERIFY(!DateFormats::monthFirst(QString(), uk));
}

void DateFormatsTest::badCustomFallsBack()
{
    const QLocale us(QLocale::English, QLocale::UnitedStates);
    // No day, or nothing at all: the system's format.
    QCOMPARE(DateFormats::shortFormat(QStringLiteral("MMMM"), us, false), DateFormats::systemWithoutYear(us));
    QCOMPARE(DateFormats::shortFormat(QStringLiteral("   "), us, false), DateFormats::systemWithoutYear(us));
}

void DateFormatsTest::longDatesFollowTheOrder()
{
    const QDate thursday(2026, 12, 17);
    QCOMPARE(english.toString(thursday, DateFormats::longFormat(QStringLiteral("d MMM"), english, false)), QStringLiteral("Thursday, 17 December"));
    QCOMPARE(english.toString(thursday, DateFormats::longFormat(QStringLiteral("MMM d"), english, false)), QStringLiteral("Thursday, December 17"));
    QCOMPARE(english.toString(thursday, DateFormats::longFormat(QStringLiteral("MM/dd"), english, true)), QStringLiteral("Thu, Dec 17"));
    const QDate lastYear(2025, 12, 11);
    QCOMPARE(english.toString(lastYear, DateFormats::longFormat(QStringLiteral("d MMM"), english, false, true)), QStringLiteral("Thursday, 11 December 2025"));
    QCOMPARE(english.toString(lastYear, DateFormats::longFormat(QStringLiteral("MMM d"), english, false, true)), QStringLiteral("Thursday, December 11, 2025"));
}

QTEST_GUILESS_MAIN(DateFormatsTest)

