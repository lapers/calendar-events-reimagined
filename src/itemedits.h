/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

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
