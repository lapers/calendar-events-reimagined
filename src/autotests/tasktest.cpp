/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "tasktest.h"
#include "../eventdatavisitor.h"
#include "../pimeventsplugin.h"
#include "fakepimdatasource.h"

#include <KCalendarCore/Calendar>
#include <KCalendarCore/Recurrence>
#include <KCalendarCore/Todo>

#include <QSignalSpy>
#include <QTest>
#include <QTimeZone>

Q_DECLARE_METATYPE(CalendarEvents::EventData)

namespace
{
const QDate today(2026, 12, 8);

KCalendarCore::Todo::Ptr addTodo(FakePimDataSource &source, qint64 id, const QString &summary, QDate due, bool completed = false)
{
    auto todo = KCalendarCore::Todo::Ptr::create();
    todo->setUid(QStringLiteral("todo-%1").arg(id));
    todo->setSummary(summary);
    if (due.isValid()) {
        todo->setDtDue(QDateTime(due, QTime(0, 0), QTimeZone::LocalTime));
        todo->setAllDay(true);
    }
    if (completed) {
        todo->setCompleted(true);
    }
    source.calendar()->addTodo(todo);
    source.setAkonadiIdForIncidence(todo, id);
    return todo;
}

QMultiHash<QDate, CalendarEvents::EventData> collect(const QSignalSpy &spy)
{
    QMultiHash<QDate, CalendarEvents::EventData> all;
    for (const auto &args : spy) {
        const auto batch = args.at(0).value<QMultiHash<QDate, CalendarEvents::EventData>>();
        for (auto it = batch.cbegin(); it != batch.cend(); ++it) {
            all.insert(it.key(), it.value());
        }
    }
    return all;
}

QStringList uids(const QList<CalendarEvents::EventData> &list)
{
    QStringList out;
    for (const auto &ed : list) {
        out << ed.uid();
    }
    out.sort();
    return out;
}
}

void TaskTest::initTestCase()
{
    qputenv("TZ", "Europe/Kyiv");
    qRegisterMetaType<QMultiHash<QDate, CalendarEvents::EventData>>();
}

void TaskTest::testSubtaskTitle()
{
    FakePimDataSource source;
    auto parent = addTodo(source, 1, QStringLiteral("Website relaunch"), QDate());
    auto child = addTodo(source, 2, QStringLiteral("Update pricing page"), today);
    child->setRelatedTo(parent->uid());

    EventDataVisitor visitor(&source, today, today);
    QVERIFY(visitor.act(child));
    const auto list = visitor.results().values(today);
    QCOMPARE(list.size(), 1);
    QCOMPARE(list.at(0).title(), QStringLiteral("Website relaunch › Update pricing page"));
}

void TaskTest::testCompletedTaskIsMinor()
{
    FakePimDataSource source;
    auto done = addTodo(source, 3, QStringLiteral("Pay electricity bill"), today, true);
    auto open = addTodo(source, 4, QStringLiteral("Send timesheet"), today);

    EventDataVisitor visitor(&source, today, today);
    QVERIFY(visitor.act(source.calendar()->todos(today, today)));
    const auto list = visitor.results().values(today);
    QCOMPARE(list.size(), 2);
    for (const auto &ed : list) {
        QCOMPARE(ed.isMinor(), ed.uid() == QStringLiteral("Akonadi-3"));
        QCOMPARE(ed.type(), CalendarEvents::EventData::Todo);
    }
}

void TaskTest::testOverdueOnToday()
{
    FakePimDataSource source;
    addTodo(source, 10, QStringLiteral("Send timesheet"), today.addDays(-4)); // overdue, in window
    addTodo(source, 11, QStringLiteral("Renew domain"), today.addDays(-7)); // edge of window
    addTodo(source, 12, QStringLiteral("Bake a cake"), QDate(2026, 11, 18)); // too old
    addTodo(source, 13, QStringLiteral("Book a haircut"), today.addDays(-6), true); // completed
    addTodo(source, 14, QStringLiteral("Website relaunch"), QDate()); // no due date
    addTodo(source, 15, QStringLiteral("Due today"), today);

    PimEventsPlugin plugin(&source);
    plugin.setTodayForTesting(today);
    QSignalSpy spy(&plugin, &PimEventsPlugin::dataReady);
    plugin.loadEventsForDateRange(QDate(2026, 11, 30), QDate(2027, 1, 10));

    const auto all = collect(spy);
    QCOMPARE(uids(all.values(today)), (QStringList{QStringLiteral("Akonadi-10-overdue"), QStringLiteral("Akonadi-11-overdue"), QStringLiteral("Akonadi-15")}));
    // The overdue copy keeps the real due date.
    for (const auto &ed : all.values(today)) {
        if (ed.uid() == QStringLiteral("Akonadi-10-overdue")) {
            QCOMPARE(ed.endDateTime().date(), today.addDays(-4));
            QVERIFY(!ed.isMinor());
        }
    }
    // On its own due date the task is still listed.
    QCOMPARE(uids(all.values(today.addDays(-4))), QStringList{QStringLiteral("Akonadi-10")});
    QCOMPARE(uids(all.values(today.addDays(-6))), QStringList{QStringLiteral("Akonadi-13")});
}

void TaskTest::testOverdueOff()
{
    FakePimDataSource source;
    source.setOverdueDays(0);
    addTodo(source, 10, QStringLiteral("Send timesheet"), today.addDays(-1));

    PimEventsPlugin plugin(&source);
    plugin.setTodayForTesting(today);
    QSignalSpy spy(&plugin, &PimEventsPlugin::dataReady);
    plugin.loadEventsForDateRange(QDate(2026, 11, 30), QDate(2027, 1, 10));
    QVERIFY(collect(spy).values(today).isEmpty());
}

void TaskTest::testOverdueCompletedStaysStruck()
{
    FakePimDataSource source;
    auto todo = addTodo(source, 10, QStringLiteral("Send timesheet"), today.addDays(-2));

    PimEventsPlugin plugin(&source);
    plugin.setTodayForTesting(today);
    plugin.loadEventsForDateRange(QDate(2026, 11, 30), QDate(2027, 1, 10));

    QSignalSpy modified(&plugin, &PimEventsPlugin::eventModified);
    QSignalSpy removed(&plugin, &PimEventsPlugin::eventRemoved);
    todo->setCompleted(true);
    plugin.calendarIncidenceChanged(todo);

    bool overdueCopyStruck = false;
    for (const auto &args : modified) {
        const auto ed = args.at(0).value<CalendarEvents::EventData>();
        if (ed.uid() == QStringLiteral("Akonadi-10-overdue")) {
            overdueCopyStruck = ed.isMinor();
        }
    }
    QVERIFY(overdueCopyStruck);
    QVERIFY(removed.isEmpty());

    // Removing the task removes its overdue copy as well.
    QSignalSpy removed2(&plugin, &PimEventsPlugin::eventRemoved);
    plugin.calendarIncidenceAboutToBeDeleted(todo);
    QStringList removedUids;
    for (const auto &args : removed2) {
        removedUids << args.at(0).toString();
    }
    QVERIFY(removedUids.contains(QStringLiteral("Akonadi-10-overdue")));
}

void TaskTest::testRecurringTaskListedOnce()
{
    // A daily task whose server copy still carries its first due date, ten
    // days ago: listed once, today, and not as overdue.
    const QDate now = QDate::currentDate();
    FakePimDataSource source;
    auto todo = addTodo(source, 20, QStringLiteral("Water the plants"), now.addDays(-10));
    todo->recurrence()->setDaily(1);

    EventDataVisitor visitor(&source, now.addDays(-20), now.addDays(30));
    QVERIFY(visitor.act(todo));
    QCOMPARE(visitor.results().keys(), QList<QDate>{now});

    PimEventsPlugin plugin(&source);
    plugin.setTodayForTesting(now);
    QSignalSpy spy(&plugin, &PimEventsPlugin::dataReady);
    plugin.loadEventsForDateRange(now.addDays(-20), now.addDays(30));
    QCOMPARE(uids(collect(spy).values(now)), QStringList{QStringLiteral("Akonadi-20")});
}

void TaskTest::testTaskWithStartListedOnDueDate()
{
    FakePimDataSource source;
    auto todo = addTodo(source, 21, QStringLiteral("Prepare slides"), QDate(2026, 12, 10));
    todo->setDtStart(QDateTime(QDate(2026, 12, 1), QTime(0, 0), QTimeZone::LocalTime));

    EventDataVisitor visitor(&source, QDate(2026, 11, 30), QDate(2027, 1, 10));
    QVERIFY(visitor.act(todo));
    QCOMPARE(visitor.results().keys(), QList<QDate>{QDate(2026, 12, 10)});
}

QTEST_MAIN(TaskTest)

#include "moc_tasktest.cpp"
