/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <KCalendarCore/Alarm>
#include <KCalendarCore/Event>
#include <KCalendarCore/Recurrence>
#include <KCalendarCore/Todo>

/// Changes the clock popup makes to events and tasks, kept free of Akonadi so
/// they can be tested.
namespace ItemEdits
{
/// Moves a task to another day, keeping its due time; a start date moves with it.
inline void moveTaskToDate(const KCalendarCore::Todo::Ptr &todo, QDate date)
{
    if (!todo->hasDueDate()) {
        todo->setDtDue(QDateTime(date, QTime(0, 0), QTimeZone::LocalTime));
        todo->setAllDay(true);
        return;
    }
    const QDateTime due = todo->dtDue(true);
    const qint64 days = due.toLocalTime().date().daysTo(date);
    if (todo->hasStartDate()) {
        todo->setDtStart(todo->dtStart().addDays(days));
    }
    todo->setDtDue(due.addDays(days), true);
}

/// Moves an event or task so it starts (a task: is due) at @p start; an event
/// keeps its duration. @p allDay switches between an all-day and a timed entry.
inline void moveTo(const KCalendarCore::Incidence::Ptr &incidence, const QDateTime &start, bool allDay)
{
    if (incidence->type() == KCalendarCore::IncidenceBase::TypeTodo) {
        const auto todo = incidence.staticCast<KCalendarCore::Todo>();
        const QDateTime oldDue = todo->hasDueDate() ? todo->dtDue(true) : start;
        if (todo->hasStartDate()) {
            todo->setDtStart(todo->dtStart().addSecs(oldDue.secsTo(start)));
        }
        todo->setDtDue(start, true);
        todo->setAllDay(allDay);
        return;
    }
    if (incidence->type() == KCalendarCore::IncidenceBase::TypeEvent) {
        const auto event = incidence.staticCast<KCalendarCore::Event>();
        const qint64 duration = event->dtStart().secsTo(event->dtEnd());
        const bool wasAllDay = event->allDay();
        event->setDtStart(start);
        if (allDay) {
            // All-day events end on their last day (inclusive in KCalendarCore).
            const qint64 days = wasAllDay ? event->dtStart().daysTo(event->dtStart().addSecs(duration)) : 0;
            event->setDtEnd(QDateTime(start.date().addDays(days), QTime(0, 0), start.timeZone()));
        } else {
            event->setDtEnd(start.addSecs(wasAllDay ? 3600 : duration));
        }
        event->setAllDay(allDay);
    }
}

/// Reminders as minutes before the start (a task: before it is due).
inline QList<int> reminderMinutes(const KCalendarCore::Incidence::Ptr &incidence)
{
    QList<int> minutes;
    const auto alarms = incidence->alarms();
    for (const auto &alarm : alarms) {
        if (alarm->enabled() && alarm->hasStartOffset()) {
            minutes << int(-alarm->startOffset().asSeconds() / 60);
        } else if (alarm->enabled() && alarm->hasEndOffset()) {
            minutes << int(-alarm->endOffset().asSeconds() / 60);
        }
    }
    std::sort(minutes.begin(), minutes.end());
    return minutes;
}

/// Replaces the reminders with display reminders @p minutes before the start
/// (a task: before it is due).
inline void setReminders(const KCalendarCore::Incidence::Ptr &incidence, const QList<int> &minutes)
{
    incidence->clearAlarms();
    const bool todo = incidence->type() == KCalendarCore::IncidenceBase::TypeTodo;
    for (const int m : minutes) {
        auto alarm = incidence->newAlarm();
        alarm->setDisplayAlarm(incidence->summary());
        if (todo) {
            alarm->setEndOffset(KCalendarCore::Duration(-qint64(m) * 60));
        } else {
            alarm->setStartOffset(KCalendarCore::Duration(-qint64(m) * 60));
        }
        alarm->setEnabled(true);
    }
}

/// A time from QML (local time) in the time zone the entry is stored in, so
/// it does not become a floating time.
inline QDateTime inZoneOf(const KCalendarCore::Incidence::Ptr &incidence, const QDateTime &dt)
{
    const QDateTime reference = incidence->type() == KCalendarCore::IncidenceBase::TypeTodo && incidence.staticCast<KCalendarCore::Todo>()->hasDueDate()
        ? incidence.staticCast<KCalendarCore::Todo>()->dtDue(true)
        : incidence->dtStart();
    if (!dt.isValid() || !reference.isValid() || dt.timeSpec() != Qt::LocalTime || reference.timeSpec() == Qt::LocalTime) {
        return dt;
    }
    return dt.toTimeZone(reference.timeZone());
}

/// Changes one field, as edited in place in the clock: "title", "location",
/// "times" ({start, end, allDay} at once),
/// "description", "start" (keeps the duration; a task: due), "end",
/// "allDay", "reminders" (list of minutes) or "priority" (tasks, 0-9).
/// Returns false for an unknown field or a value that does not fit.
inline bool applyField(const KCalendarCore::Incidence::Ptr &incidence, const QString &field, const QVariant &value)
{
    if (field == QLatin1String("title")) {
        const QString title = value.toString().trimmed();
        if (title.isEmpty()) {
            return false;
        }
        incidence->setSummary(title);
    } else if (field == QLatin1String("location")) {
        incidence->setLocation(value.toString().trimmed());
    } else if (field == QLatin1String("description")) {
        incidence->setDescription(value.toString(), false);
    } else if (field == QLatin1String("times")) {
        // Start, end and all day together, so they are saved at once.
        const QVariantMap times = value.toMap();
        const bool allDay = times.value(QStringLiteral("allDay"), incidence->allDay()).toBool();
        QDateTime start = inZoneOf(incidence, times.value(QStringLiteral("start")).toDateTime());
        if (!start.isValid()) {
            return false;
        }
        if (allDay) {
            start = QDateTime(start.date(), QTime(0, 0), start.timeZone());
        }
        const bool isEvent = incidence->type() == KCalendarCore::IncidenceBase::TypeEvent;
        const QDateTime end = inZoneOf(incidence, times.value(QStringLiteral("end")).toDateTime());
        if (isEvent && !allDay && end.isValid() && end <= start) {
            return false;
        }
        moveTo(incidence, start, allDay);
        if (isEvent && !allDay && end.isValid()) {
            incidence.staticCast<KCalendarCore::Event>()->setDtEnd(end);
        }
    } else if (field == QLatin1String("start")) {
        const QDateTime start = inZoneOf(incidence, value.toDateTime());
        if (!start.isValid()) {
            return false;
        }
        moveTo(incidence, start, incidence->allDay());
    } else if (field == QLatin1String("end")) {
        const QDateTime end = inZoneOf(incidence, value.toDateTime());
        if (incidence->type() != KCalendarCore::IncidenceBase::TypeEvent || !end.isValid() || end <= incidence->dtStart()) {
            return false;
        }
        incidence.staticCast<KCalendarCore::Event>()->setDtEnd(end);
    } else if (field == QLatin1String("allDay")) {
        const QDateTime start = incidence->type() == KCalendarCore::IncidenceBase::TypeTodo
            ? incidence.staticCast<KCalendarCore::Todo>()->dtDue(true)
            : incidence->dtStart();
        const bool allDay = value.toBool();
        moveTo(incidence, allDay ? QDateTime(start.date(), QTime(0, 0), start.timeZone()) : QDateTime(start.date(), QTime(9, 0), start.timeZone()), allDay);
    } else if (field == QLatin1String("reminders")) {
        QList<int> minutes;
        const auto list = value.toList();
        for (const auto &v : list) {
            minutes << v.toInt();
        }
        setReminders(incidence, minutes);
    } else if (field == QLatin1String("priority")) {
        if (incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
            return false;
        }
        incidence->setPriority(qBound(0, value.toInt(), 9));
    } else {
        return false;
    }
    return true;
}

/// Removes one occurrence from a recurring series (EXDATE).
inline void excludeOccurrence(const KCalendarCore::Incidence::Ptr &series, const QDateTime &occurrence)
{
    if (series->allDay()) {
        series->recurrence()->addExDate(occurrence.toLocalTime().date());
    } else {
        series->recurrence()->addExDateTime(occurrence.toTimeZone(series->dtStart().timeZone()));
    }
}

/// Undoes excludeOccurrence().
inline void includeOccurrence(const KCalendarCore::Incidence::Ptr &series, const QDateTime &occurrence)
{
    auto *recurrence = series->recurrence();
    if (series->allDay()) {
        auto dates = recurrence->exDates();
        dates.removeAll(occurrence.toLocalTime().date());
        recurrence->setExDates(dates);
    } else {
        auto dateTimes = recurrence->exDateTimes();
        dateTimes.removeIf([&occurrence](const QDateTime &dt) {
            return dt == occurrence;
        });
        recurrence->setExDateTimes(dateTimes);
    }
}
}
