/*
 * SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#include "eventdatavisitor.h"
#include "incidenceflags.h"
#include "taskregistry.h"

#include <KCalendarCore/Calendar>
#include <KCalendarCore/Todo>
#include "pimdatasource.h"
#include "pimeventsplugin_debug.h"

BaseEventDataVisitor::BaseEventDataVisitor(PimDataSource *dataSource, QDate start, QDate end)
    : mDataSource(dataSource)
    , mStart(start)
    , mEnd(end)
{
}

BaseEventDataVisitor::~BaseEventDataVisitor() = default;

bool BaseEventDataVisitor::act(const KCalendarCore::Incidence::Ptr &incidence)
{
    return incidence->accept(*this, incidence);
}

bool BaseEventDataVisitor::act(const KCalendarCore::Event::List &events)
{
    bool ok = false;
    for (const KCalendarCore::Event::Ptr &event : events) {
        ok = event.staticCast<KCalendarCore::IncidenceBase>()->accept(*this, event) || ok;
    }
    return ok;
}

bool BaseEventDataVisitor::act(const KCalendarCore::Todo::List &todos)
{
    bool ok = false;
    for (const KCalendarCore::Todo::Ptr &todo : todos) {
        ok = todo.staticCast<KCalendarCore::IncidenceBase>()->accept(*this, todo) || ok;
    }
    return ok;
}

bool BaseEventDataVisitor::isInRange(QDate start, QDate end) const
{
    if (!mStart.isValid() || !mEnd.isValid()) {
        return true;
    }

    if (!end.isValid() && start >= mStart && start <= mEnd) {
        return true;
    } else if (start < mStart) {
        return end >= mStart;
    } else if (end > mEnd) {
        return start <= mEnd;
    } else {
        return true;
    }
}

QString BaseEventDataVisitor::generateUid(const KCalendarCore::Incidence::Ptr &incidence, const QDateTime &recurrenceId) const
{
    // Get a corresponding Akonadi Item: Akonadi ID is the only reliably unique
    // and persistent identifier when dealing with incidences from multiple
    // calendars
    const qint64 itemId = mDataSource->akonadiIdForIncidence(incidence);
    if (itemId <= 0) {
        // Can this happen? What do we do now?!
        return {};
    }

    if (recurrenceId.isValid()) {
        return QStringLiteral("Akonadi-%1-%2").arg(itemId).arg(recurrenceId.toString(QStringLiteral("yyyyMMddThhmmsst")));
    } else {
        return QStringLiteral("Akonadi-%1").arg(itemId);
    }
}

QList<CalendarEvents::EventData>
BaseEventDataVisitor::explodeIncidenceOccurences(const CalendarEvents::EventData &ed, const KCalendarCore::Incidence::Ptr &incidence, bool &ok)
{
    Q_ASSERT(incidence->recurs());

    const qint64 duration = ed.startDateTime().secsTo(ed.endDateTime());

    // Occurrences that have an exception (an incidence with the same UID and
    // a RECURRENCE-ID) are replaced by that exception, which is listed on its
    // own; showing both would duplicate the occurrence.
    const KCalendarCore::Incidence::List exceptions = mDataSource->calendar() ? mDataSource->calendar()->instances(incidence) : KCalendarCore::Incidence::List();
    const auto isOverridden = [&exceptions, &incidence](const QDateTime &occurrence) {
        for (const auto &exception : exceptions) {
            const QDateTime recurrenceId = exception->recurrenceId();
            if (incidence->allDay() ? recurrenceId.date() == occurrence.date() : recurrenceId == occurrence) {
                return true;
            }
        }
        return false;
    };

    QDateTime rec(mStart.addDays(-1), QTime(0, 0, 0));
    rec = incidence->recurrence()->getNextDateTime(rec);
    QList<CalendarEvents::EventData> results;
    while (rec.isValid() && rec.date() <= mEnd) {
        if (isOverridden(rec)) {
            rec = incidence->recurrence()->getNextDateTime(rec);
            continue;
        }
        CalendarEvents::EventData copy = ed;
        QDateTime dt;
        if (incidence->allDay()) {
            dt = QDateTime(rec.date(), QTime(0, 0, 0), Qt::LocalTime);
        } else {
            dt = rec.toLocalTime();
        }
        copy.setStartDateTime(dt);
        copy.setEndDateTime(dt.addSecs(duration));
        copy.setUid(generateUid(incidence, rec));
        if (!copy.title().isEmpty()) {
            TaskRegistry::insert(copy.title(),
                                 copy.endDateTime(),
                                 mDataSource->akonadiIdForIncidence(incidence),
                                 incidence->type() == KCalendarCore::IncidenceBase::TypeTodo ? TaskRegistry::Task : TaskRegistry::Event,
                                 incidence->recurs());
        }

        results.push_back(copy);

        rec = incidence->recurrence()->getNextDateTime(rec);
    }

    ok = true;
    return results;
}

EventDataVisitor::EventDataVisitor(PimDataSource *dataSource, const QDate &start, const QDate &end)
    : BaseEventDataVisitor(dataSource, start, end)
{
}

EventDataVisitor::~EventDataVisitor() = default;

const QMultiHash<QDate, CalendarEvents::EventData> &EventDataVisitor::results() const
{
    return mResults;
}

bool EventDataVisitor::visit(const KCalendarCore::Incidence::Ptr &incidence, CalendarEvents::EventData::EventType type)
{
    // A cancelled meeting or cancelled occurrence is not shown at all (the
    // owner, 2026-12-16: struck-through entries stay forever, a cancelled
    // series without an end for years). A cancelled exception still hides
    // its occurrence of the series (see explodeIncidenceOccurences).
    if (type == CalendarEvents::EventData::Event && IncidenceFlags::isCancelled(incidence)) {
        return true;
    }
    CalendarEvents::EventData data = incidenceData(incidence);
    data.setEventType(type);
    if (incidence->type() == KCalendarCore::IncidenceBase::TypeTodo) {
        // A task is listed on its due date only, a recurring one on the due
        // date of its current occurrence: its future occurrences and the days
        // between start and due date would fill every cell of the month.
        const auto todo = incidence.staticCast<KCalendarCore::Todo>();
        if (todo->hasDueDate() && todo->recurs()) {
            // Servers (Google Tasks) often keep the first due date of a
            // recurring task; list it on its next occurrence from today on.
            const QDateTime fromToday(QDate::currentDate(), QTime(0, 0), QTimeZone::LocalTime);
            const QDateTime occurrence = todo->recurrence()->getNextDateTime(fromToday.addSecs(-1));
            if (occurrence.isValid()) {
                const QDateTime due = todo->hasStartDate() ? occurrence.addSecs(todo->dtStart().secsTo(todo->dtDue(true))) : occurrence;
                if (due > todo->dtDue()) {
                    data.setEndDateTime(due.toLocalTime());
                    TaskRegistry::insert(data.title(), data.endDateTime(), mDataSource->akonadiIdForIncidence(incidence), TaskRegistry::Task, true);
                }
            }
        }
        if (todo->hasDueDate()) {
            data.setStartDateTime(data.endDateTime());
        }
        if (isInRange(data.startDateTime().date(), data.endDateTime().date())) {
            insertResult(data);
            return true;
        }
        return false;
    }
    if (incidence->recurs()) {
        bool ok = false;
        const auto list = explodeIncidenceOccurences(data, incidence, ok);
        if (ok) {
            for (const auto &dataCalendar : list) {
                insertResult(dataCalendar);
            }
        }
        return ok;
    } else if (isInRange(data.startDateTime().date(), data.endDateTime().date())) {
        insertResult(data);
        return true;
    }

    return false;
}

void EventDataVisitor::addOverdue(const KCalendarCore::Todo::Ptr &todo, QDate today)
{
    const QString uid = generateUid(todo);
    if (uid.isEmpty()) {
        return;
    }
    CalendarEvents::EventData data = incidenceData(todo);
    data.setEventType(CalendarEvents::EventData::Todo);
    data.setUid(uid + QLatin1String("-overdue"));
    mResults.insert(today, data);
}

bool EventDataVisitor::visit(const KCalendarCore::Event::Ptr &event)
{
    return visit(event, CalendarEvents::EventData::Event);
}

bool EventDataVisitor::visit(const KCalendarCore::Todo::Ptr &todo)
{
    return visit(todo, CalendarEvents::EventData::Todo);
}

void EventDataVisitor::insertResult(const CalendarEvents::EventData &result)
{
    QDate d = result.startDateTime().date();
    const QDate end = result.endDateTime().date();

    // Agenda without start date will be placed at the end (due) date
    if (!d.isValid()) {
        mResults.insert(end, result);
        return;
    }

    while (d <= end) {
        mResults.insert(d, result);
        d = d.addDays(1);
    }
}

CalendarEvents::EventData EventDataVisitor::incidenceData(const KCalendarCore::Incidence::Ptr &incidence) const
{
    CalendarEvents::EventData data;
    // A subtask (RELATED-TO) is shown as "Parent › Subtask"; a cancelled
    // entry loses its "cancelled" prefix, as the clock strikes it through.
    QString title = IncidenceFlags::titleWithoutCancelledPrefix(incidence->summary());
    const QString parentUid = incidence->relatedTo();
    if (!parentUid.isEmpty() && mDataSource->calendar()) {
        if (const auto parent = mDataSource->calendar()->incidence(parentUid)) {
            title = parent->summary() + QStringLiteral(" › ") + title;
        }
    }
    data.setTitle(title);
    data.setDescription(incidence->description());
    data.setIsAllDay(incidence->allDay());
    // Minor: shown dimmed and struck through by the clock, and not counted as
    // an event in the month grid.
    data.setIsMinor(IncidenceFlags::isCancelled(incidence) || IncidenceFlags::isCompletedTodo(incidence));
    data.setUid(generateUid(incidence));
    data.setStartDateTime(incidence->dtStart().toLocalTime());
    data.setEndDateTime(incidence->dateTime(KCalendarCore::Incidence::RoleEnd).toLocalTime());
    data.setEventColor(mDataSource->calendarColorForIncidence(incidence));
    TaskRegistry::insert(data.title(),
                         data.endDateTime(),
                         mDataSource->akonadiIdForIncidence(incidence),
                         incidence->type() == KCalendarCore::IncidenceBase::TypeTodo ? TaskRegistry::Task : TaskRegistry::Event,
                                 incidence->recurs());
    return data;
}

EventDataIdVisitor::EventDataIdVisitor(PimDataSource *dataSource, QDate start, QDate end)
    : BaseEventDataVisitor(dataSource, start, end)
{
}

const QStringList &EventDataIdVisitor::results() const
{
    return mResults;
}

bool EventDataIdVisitor::visit(const KCalendarCore::Event::Ptr &event)
{
    return visit(event.staticCast<KCalendarCore::Incidence>());
}

bool EventDataIdVisitor::visit(const KCalendarCore::Todo::Ptr &todo)
{
    return visit(todo.staticCast<KCalendarCore::Incidence>());
}

bool EventDataIdVisitor::visit(const KCalendarCore::Incidence::Ptr &incidence)
{
    // Tasks are listed once (see EventDataVisitor::visit), recurring or not.
    if (incidence->recurs() && incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        CalendarEvents::EventData ed;
        bool ok = false;
        const auto list = explodeIncidenceOccurences(ed, incidence, ok);
        if (ok) {
            for (const auto &data : list) {
                mResults.push_back(data.uid());
            }
        }
        if (incidence->type() == KCalendarCore::IncidenceBase::TypeTodo) {
            const QString overdue = overdueUid(incidence);
            if (!overdue.isEmpty()) {
                mResults.push_back(overdue);
                ok = true;
            }
        }
        return ok;
    } else {
        // Same UID as EventDataVisitor gives a non-recurring incidence (an
        // exception included), so the clock can match it on removal.
        mResults.push_back(generateUid(incidence));
    }
    if (incidence->type() == KCalendarCore::IncidenceBase::TypeTodo) {
        // Its copy on today, if it was listed as overdue (harmless otherwise).
        const QString overdue = overdueUid(incidence);
        if (!overdue.isEmpty()) {
            mResults.push_back(overdue);
        }
    }
    return true;
}
