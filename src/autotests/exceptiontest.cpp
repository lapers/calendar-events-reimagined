/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "exceptiontest.h"
#include "../eventdatavisitor.h"
#include "../incidenceflags.h"
#include "fakepimdatasource.h"

#include <KCalendarCore/Calendar>
#include <KCalendarCore/Event>

#include <QTest>
#include <QTimeZone>

namespace
{
const QTimeZone kyiv("Europe/Kyiv");

// A weekly meeting on Tuesdays 12:00-13:00 (Kyiv) with the 2026-12-08
// occurrence cancelled by the organiser, the way Google delivers it: a second
// item with the same UID, a RECURRENCE-ID and a prefixed title.
struct Series {
    KCalendarCore::Event::Ptr series;
    KCalendarCore::Event::Ptr exception;
};

Series addSeriesWithException(FakePimDataSource &source, bool allDay)
{
    Series s;
    s.series = KCalendarCore::Event::Ptr::create();
    s.series->setUid(QStringLiteral("weekly-sync@example.com"));
    s.series->setSummary(QStringLiteral("Team sync"));
    if (allDay) {
        s.series->setDtStart(QDateTime(QDate(2026, 11, 24), QTime(0, 0), kyiv));
        s.series->setDtEnd(QDateTime(QDate(2026, 11, 24), QTime(0, 0), kyiv));
        s.series->setAllDay(true);
    } else {
        s.series->setDtStart(QDateTime(QDate(2026, 11, 24), QTime(12, 0), kyiv));
        s.series->setDtEnd(QDateTime(QDate(2026, 11, 24), QTime(13, 0), kyiv));
    }
    s.series->recurrence()->setWeekly(1);
    source.calendar()->addEvent(s.series);
    source.setAkonadiIdForIncidence(s.series, 6685);

    s.exception = KCalendarCore::Event::Ptr(s.series->clone());
    s.exception->clearRecurrence();
    const QDateTime occurrence = s.series->dtStart().addDays(14);
    s.exception->setRecurrenceId(occurrence);
    s.exception->setDtStart(occurrence);
    s.exception->setDtEnd(allDay ? occurrence : occurrence.addSecs(3600));
    s.exception->setSummary(QStringLiteral("СКАСОВАНО: Team sync"));
    source.calendar()->addEvent(s.exception);
    source.setAkonadiIdForIncidence(s.exception, 6687);
    return s;
}
}

void ExceptionTest::initTestCase()
{
    qputenv("TZ", "Europe/Kyiv");
}

void ExceptionTest::testExceptionReplacesOccurrence()
{
    FakePimDataSource source;
    const auto s = addSeriesWithException(source, false);

    const QDate start(2026, 11, 30);
    const QDate end(2026, 12, 20);
    EventDataVisitor visitor(&source, start, end);
    QVERIFY(visitor.act(source.calendar()->events(start, end)));

    // The cancelled occurrence is gone: neither the exception nor the
    // series' own occurrence is shown on that day.
    QVERIFY(visitor.results().values(QDate(2026, 12, 8)).isEmpty());

    const auto normalDay = visitor.results().values(QDate(2026, 12, 1));
    QCOMPARE(normalDay.size(), 1);
    QCOMPARE(normalDay.at(0).title(), QStringLiteral("Team sync"));
    QVERIFY(!normalDay.at(0).isMinor());
    QCOMPARE(visitor.results().values(QDate(2026, 12, 15)).size(), 1);

    // Removing the exception emits the same UID the clock received.
    EventDataIdVisitor idVisitor(&source, start, end);
    QVERIFY(idVisitor.act(s.exception));
    QCOMPARE(idVisitor.results(), QStringList{QStringLiteral("Akonadi-6687")});

    // Removing the series emits no UID for the replaced occurrence.
    EventDataIdVisitor seriesIdVisitor(&source, start, end);
    QVERIFY(seriesIdVisitor.act(s.series));
    QCOMPARE(seriesIdVisitor.results().size(), 2);
}

void ExceptionTest::testAllDayExceptionReplacesOccurrence()
{
    FakePimDataSource source;
    addSeriesWithException(source, true);

    const QDate start(2026, 11, 30);
    const QDate end(2026, 12, 20);
    EventDataVisitor visitor(&source, start, end);
    QVERIFY(visitor.act(source.calendar()->events(start, end)));

    QVERIFY(visitor.results().values(QDate(2026, 12, 8)).isEmpty());
    QCOMPARE(visitor.results().values(QDate(2026, 12, 1)).size(), 1);
}

void ExceptionTest::testCancelledStatusHidesOccurrenceAndSeries()
{
    // The way the fixed Google resource stores a cancelled occurrence:
    // STATUS:CANCELLED, the series' title, no prefix.
    FakePimDataSource source;
    const auto s = addSeriesWithException(source, false);
    s.exception->setSummary(QStringLiteral("Team sync"));
    s.exception->setStatus(KCalendarCore::Incidence::StatusCanceled);

    const QDate start(2026, 11, 30);
    const QDate end(2026, 12, 20);
    EventDataVisitor visitor(&source, start, end);
    QVERIFY(visitor.act(source.calendar()->events(start, end)));
    QVERIFY(visitor.results().values(QDate(2026, 12, 8)).isEmpty());
    QCOMPARE(visitor.results().values(QDate(2026, 12, 15)).size(), 1);

    // A whole series marked cancelled (no end date) shows nowhere.
    s.series->setStatus(KCalendarCore::Incidence::StatusCanceled);
    EventDataVisitor seriesVisitor(&source, start, end);
    seriesVisitor.act(source.calendar()->events(start, end));
    QVERIFY(seriesVisitor.results().isEmpty());
}

void ExceptionTest::testCancelledDetection_data()
{
    QTest::addColumn<QString>("summary");
    QTest::addColumn<bool>("cancelled");
    QTest::newRow("google uk") << QStringLiteral("СКАСОВАНО: Daily stand-up") << true;
    QTest::newRow("google uk lower") << QStringLiteral("Скасовано: Daily") << true;
    QTest::newRow("google en") << QStringLiteral("Canceled: Standup") << true;
    QTest::newRow("plain") << QStringLiteral("Weekly 1:1 with Olena") << false;
    QTest::newRow("word inside") << QStringLiteral("Discuss cancelled: orders") << false;
}

void ExceptionTest::testCancelledDetection()
{
    QFETCH(QString, summary);
    QFETCH(bool, cancelled);
    auto event = KCalendarCore::Event::Ptr::create();
    event->setSummary(summary);
    QCOMPARE(IncidenceFlags::isCancelled(event), cancelled);

    event->setSummary(QStringLiteral("Anything"));
    event->setStatus(KCalendarCore::Incidence::StatusCanceled);
    QVERIFY(IncidenceFlags::isCancelled(event));
}

QTEST_MAIN(ExceptionTest)

#include "moc_exceptiontest.cpp"
