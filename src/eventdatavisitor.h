/*
 * SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#pragma once

#include <CalendarEvents/CalendarEventsPlugin>
#include <KCalendarCore/Visitor>
#include <QMultiHash>

class PimDataSource;
class BaseEventDataVisitor : public KCalendarCore::Visitor
{
public:
    ~BaseEventDataVisitor() override;

    [[nodiscard]] bool act(const KCalendarCore::Incidence::Ptr &incidence);
    [[nodiscard]] bool act(const KCalendarCore::Event::List &events);
    [[nodiscard]] bool act(const KCalendarCore::Todo::List &todos);

protected:
    BaseEventDataVisitor(PimDataSource *dataSource, QDate start, QDate end);

    [[nodiscard]] QString generateUid(const KCalendarCore::Incidence::Ptr &incidence, const QDateTime &recurrenceId = {}) const;
    [[nodiscard]] bool isInRange(QDate start, QDate end) const;

    [[nodiscard]] QList<CalendarEvents::EventData>
    explodeIncidenceOccurences(const CalendarEvents::EventData &ed, const KCalendarCore::Incidence::Ptr &incidence, bool &ok);

protected:
    PimDataSource *const mDataSource;
    const QDate mStart;
    const QDate mEnd;
};

class EventDataVisitor : public BaseEventDataVisitor
{
public:
    EventDataVisitor(PimDataSource *dataSource, const QDate &start, const QDate &end);
    ~EventDataVisitor() override;

    const QMultiHash<QDate, CalendarEvents::EventData> &results() const;

    /// Adds an overdue task to the list of @p today, keeping its real due
    /// date so the clock can say since when it is overdue. It gets its own
    /// UID (overdueUid) next to the one on its due date.
    void addOverdue(const KCalendarCore::Todo::Ptr &todo, QDate today);

protected:
    bool visit(const KCalendarCore::Event::Ptr &event) override;
    bool visit(const KCalendarCore::Todo::Ptr &todo) override;
    bool visit(const KCalendarCore::Journal::Ptr &) override
    {
        return false;
    }

    bool visit(const KCalendarCore::FreeBusy::Ptr &) override
    {
        return false;
    }

private:
    void insertResult(const CalendarEvents::EventData &result);

    [[nodiscard]] bool visit(const KCalendarCore::Incidence::Ptr &incidence, CalendarEvents::EventData::EventType eventType);
    CalendarEvents::EventData incidenceData(const KCalendarCore::Incidence::Ptr &incidence) const;

    QMultiHash<QDate, CalendarEvents::EventData> mResults;
};

class EventDataIdVisitor : public BaseEventDataVisitor
{
public:
    explicit EventDataIdVisitor(PimDataSource *dataSource, QDate start, QDate end);

    /// UID of the copy of a task listed on today while it is overdue.
    [[nodiscard]] QString overdueUid(const KCalendarCore::Incidence::Ptr &todo) const
    {
        const QString uid = generateUid(todo);
        return uid.isEmpty() ? uid : uid + QLatin1String("-overdue");
    }

    /// UID of one occurrence of a recurring incidence.
    [[nodiscard]] QString occurrenceUid(const KCalendarCore::Incidence::Ptr &incidence, const QDateTime &occurrence) const
    {
        return generateUid(incidence, occurrence);
    }

    const QStringList &results() const;

protected:
    bool visit(const KCalendarCore::Event::Ptr &event) override;
    bool visit(const KCalendarCore::Todo::Ptr &todo) override;
    bool visit(const KCalendarCore::Journal::Ptr &) override
    {
        return false;
    }

    bool visit(const KCalendarCore::FreeBusy::Ptr &) override
    {
        return false;
    }

private:
    bool visit(const KCalendarCore::Incidence::Ptr &incidence);

    QStringList mResults;
};
