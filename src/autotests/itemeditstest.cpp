/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "itemeditstest.h"
#include "../itemedits.h"
#include "../meetinglinks.h"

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

void ItemEditsTest::testMeetingLinks_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("url");
    QTest::addColumn<QString>("service");
    QTest::newRow("teams wrapped by google")
        << QStringLiteral("Join: https://www.google.com/url?q=https://teams.microsoft.com/l/meetup-join/19%253ameeting_X%2540thread.v2/0?context%3D%257b%2522Tid%2522%257d&sa=D&source=calendar")
        << QStringLiteral("https://teams.microsoft.com/l/meetup-join/19%3ameeting_X%40thread.v2/0?context=%7b%22Tid%22%7d")
        << QStringLiteral("Microsoft Teams");
    QTest::newRow("meet") << QStringLiteral("Video call: https://meet.google.com/abc-defg-hij\nMore phone numbers")
                          << QStringLiteral("https://meet.google.com/abc-defg-hij") << QStringLiteral("Google Meet");
    QTest::newRow("zoom in brackets") << QStringLiteral("(https://us02web.zoom.us/j/123456789)")
                                      << QStringLiteral("https://us02web.zoom.us/j/123456789") << QStringLiteral("Zoom");
    QTest::newRow("plain link is no meeting") << QStringLiteral("Agenda: https://example.com/doc") << QString() << QString();
    QTest::newRow("nothing") << QStringLiteral("Bring the slides") << QString() << QString();
}

void ItemEditsTest::testMeetingLinks()
{
    QFETCH(QString, text);
    QFETCH(QString, url);
    QFETCH(QString, service);
    const auto link = MeetingLinks::find({QString(), text});
    QCOMPARE(link.service, service);
    if (!url.isEmpty()) {
        QCOMPARE(QUrl(link.url), QUrl(url));
    }
}

void ItemEditsTest::testApplyField()
{
    auto event = KCalendarCore::Event::Ptr::create();
    event->setSummary(QStringLiteral("Dentist"));
    event->setDtStart(QDateTime(QDate(2026, 12, 10), QTime(10, 0), kyiv));
    event->setDtEnd(QDateTime(QDate(2026, 12, 10), QTime(10, 45), kyiv));

    QVERIFY(!ItemEdits::applyField(event, QStringLiteral("title"), QStringLiteral("  ")));
    QCOMPARE(event->summary(), QStringLiteral("Dentist"));
    QVERIFY(ItemEdits::applyField(event, QStringLiteral("title"), QStringLiteral("Dentist, check-up")));
    QCOMPARE(event->summary(), QStringLiteral("Dentist, check-up"));

    QVERIFY(ItemEdits::applyField(event, QStringLiteral("location"), QStringLiteral(" 5 Main Street ")));
    QCOMPARE(event->location(), QStringLiteral("5 Main Street"));

    // Moving the start keeps the duration.
    QVERIFY(ItemEdits::applyField(event, QStringLiteral("start"), QDateTime(QDate(2026, 12, 11), QTime(15, 0), kyiv)));
    QCOMPARE(event->dtEnd(), QDateTime(QDate(2026, 12, 11), QTime(15, 45), kyiv));

    // An end before the start is refused.
    QVERIFY(!ItemEdits::applyField(event, QStringLiteral("end"), QDateTime(QDate(2026, 12, 11), QTime(14, 0), kyiv)));
    QVERIFY(ItemEdits::applyField(event, QStringLiteral("end"), QDateTime(QDate(2026, 12, 11), QTime(16, 30), kyiv)));
    QCOMPARE(event->dtEnd(), QDateTime(QDate(2026, 12, 11), QTime(16, 30), kyiv));

    // Several times at once; local times from QML stay in the entry's zone.
    QVariantMap times{{QStringLiteral("start"), QDateTime(QDate(2026, 12, 12), QTime(9, 0), QTimeZone::LocalTime)},
                      {QStringLiteral("end"), QDateTime(QDate(2026, 12, 12), QTime(9, 30), QTimeZone::LocalTime)},
                      {QStringLiteral("allDay"), false}};
    QVERIFY(ItemEdits::applyField(event, QStringLiteral("times"), times));
    QCOMPARE(event->dtStart().timeZone(), kyiv);
    QCOMPARE(event->dtStart(), QDateTime(QDate(2026, 12, 12), QTime(9, 0), kyiv));
    QCOMPARE(event->dtEnd(), QDateTime(QDate(2026, 12, 12), QTime(9, 30), kyiv));
    times[QStringLiteral("end")] = QDateTime(QDate(2026, 12, 12), QTime(8, 0), QTimeZone::LocalTime);
    QVERIFY(!ItemEdits::applyField(event, QStringLiteral("times"), times));

    QVERIFY(!ItemEdits::applyField(event, QStringLiteral("priority"), 3)); // events have no priority here
    QVERIFY(!ItemEdits::applyField(event, QStringLiteral("nonsense"), 1));
}

void ItemEditsTest::testReminders()
{
    auto event = KCalendarCore::Event::Ptr::create();
    event->setDtStart(QDateTime(QDate(2026, 12, 15), QTime(12, 0), kyiv));
    event->setDtEnd(QDateTime(QDate(2026, 12, 15), QTime(13, 0), kyiv));
    QVERIFY(ItemEdits::applyField(event, QStringLiteral("reminders"), QVariantList{120, 0, 60}));
    QCOMPARE(ItemEdits::reminderMinutes(event), (QList<int>{0, 60, 120}));
    QCOMPARE(event->alarms().first()->time().isValid(), true);

    auto todo = KCalendarCore::Todo::Ptr::create();
    todo->setDtDue(QDateTime(QDate(2026, 12, 18), QTime(17, 0), kyiv));
    QVERIFY(ItemEdits::applyField(todo, QStringLiteral("reminders"), QVariantList{1440}));
    QCOMPARE(ItemEdits::reminderMinutes(todo), QList<int>{1440});
    QVERIFY(ItemEdits::applyField(todo, QStringLiteral("priority"), 12));
    QCOMPARE(todo->priority(), 9);
}

QTEST_MAIN(ItemEditsTest)

#include "moc_itemeditstest.cpp"
