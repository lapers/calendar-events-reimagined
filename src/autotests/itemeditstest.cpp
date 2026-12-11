/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "itemeditstest.h"
#include "../itemedits.h"

#include <KCalendarCore/MemoryCalendar>

#include <QTest>
#include <QTimeZone>

namespace
{
const QTimeZone kyiv("Europe/Kyiv");
}

void ItemEditsTest::initTestCase()
{
    qputenv("TZ", "Europe/Kyiv");
}

void ItemEditsTest::testMoveAllDayTask()
{
    auto todo = KCalendarCore::Todo::Ptr::create();
    todo->setDtDue(QDateTime(QDate(2026, 12, 2), QTime(0, 0), QTimeZone::LocalTime));
    todo->setAllDay(true);
    ItemEdits::moveTaskToDate(todo, QDate(2026, 12, 9));
    QCOMPARE(todo->dtDue().date(), QDate(2026, 12, 9));
    QVERIFY(todo->allDay());
}

void ItemEditsTest::testMoveTimedTaskWithStart()
{
    auto todo = KCalendarCore::Todo::Ptr::create();
    todo->setDtStart(QDateTime(QDate(2026, 12, 3), QTime(9, 0), kyiv));
    todo->setDtDue(QDateTime(QDate(2026, 12, 4), QTime(18, 0), kyiv));
    ItemEdits::moveTaskToDate(todo, QDate(2026, 12, 8));
    QCOMPARE(todo->dtDue(), QDateTime(QDate(2026, 12, 8), QTime(18, 0), kyiv));
    QCOMPARE(todo->dtStart(), QDateTime(QDate(2026, 12, 7), QTime(9, 0), kyiv));
}

void ItemEditsTest::testMoveEventKeepsDuration()
{
    auto event = KCalendarCore::Event::Ptr::create();
    event->setDtStart(QDateTime(QDate(2026, 12, 10), QTime(15, 0), kyiv));
    event->setDtEnd(QDateTime(QDate(2026, 12, 10), QTime(15, 45), kyiv));
    ItemEdits::moveTo(event, QDateTime(QDate(2026, 12, 11), QTime(9, 30), kyiv), false);
    QCOMPARE(event->dtStart(), QDateTime(QDate(2026, 12, 11), QTime(9, 30), kyiv));
    QCOMPARE(event->dtEnd(), QDateTime(QDate(2026, 12, 11), QTime(10, 15), kyiv));
}

void ItemEditsTest::testEventToAllDayAndBack()
{
    auto event = KCalendarCore::Event::Ptr::create();
    event->setDtStart(QDateTime(QDate(2026, 12, 10), QTime(15, 0), kyiv));
    event->setDtEnd(QDateTime(QDate(2026, 12, 10), QTime(15, 45), kyiv));
    ItemEdits::moveTo(event, QDateTime(QDate(2026, 12, 12), QTime(0, 0), kyiv), true);
    QVERIFY(event->allDay());
    QCOMPARE(event->dtStart().date(), QDate(2026, 12, 12));
    QCOMPARE(event->dtEnd().date(), QDate(2026, 12, 12));

    ItemEdits::moveTo(event, QDateTime(QDate(2026, 12, 12), QTime(10, 0), kyiv), false);
    QVERIFY(!event->allDay());
    QCOMPARE(event->dtEnd(), QDateTime(QDate(2026, 12, 12), QTime(11, 0), kyiv));
}

void ItemEditsTest::testExcludeAndIncludeOccurrence()
{
    KCalendarCore::MemoryCalendar calendar(kyiv);
    auto event = KCalendarCore::Event::Ptr::create();
    event->setDtStart(QDateTime(QDate(2026, 12, 7), QTime(13, 0), kyiv));
    event->setDtEnd(QDateTime(QDate(2026, 12, 7), QTime(13, 30), kyiv));
    event->recurrence()->setWeekly(1);
    const QDateTime occurrence(QDate(2026, 12, 14), QTime(13, 0), kyiv);
    QVERIFY(event->recursAt(occurrence));

    // The clock hands over local time; the series is in Europe/Kyiv.
    ItemEdits::excludeOccurrence(event, occurrence.toLocalTime());
    QVERIFY(!event->recursAt(occurrence));
    QVERIFY(event->recursAt(occurrence.addDays(7)));

    ItemEdits::includeOccurrence(event, occurrence);
    QVERIFY(event->recursAt(occurrence));
}

void ItemEditsTest::testExcludeAllDayOccurrence()
{
    auto event = KCalendarCore::Event::Ptr::create();
    event->setDtStart(QDateTime(QDate(2026, 12, 7), QTime(0, 0), kyiv));
    event->setDtEnd(QDateTime(QDate(2026, 12, 7), QTime(0, 0), kyiv));
    event->setAllDay(true);
    event->recurrence()->setDaily(1);
    ItemEdits::excludeOccurrence(event, QDateTime(QDate(2026, 12, 9), QTime(0, 0), QTimeZone::LocalTime));
    QVERIFY(!event->recursOn(QDate(2026, 12, 9), kyiv));
    QVERIFY(event->recursOn(QDate(2026, 12, 10), kyiv));
    ItemEdits::includeOccurrence(event, QDateTime(QDate(2026, 12, 9), QTime(0, 0), QTimeZone::LocalTime));
    QVERIFY(event->recursOn(QDate(2026, 12, 9), kyiv));
}

QTEST_MAIN(ItemEditsTest)

#include "moc_itemeditstest.cpp"
