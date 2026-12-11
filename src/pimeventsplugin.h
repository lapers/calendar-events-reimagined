/*
 * SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#pragma once

#include <CalendarEvents/CalendarEventsPlugin>
#include <KCalendarCore/Calendar>
#include <KCalendarCore/Todo>

#include <QSet>

#include <memory>

namespace Akonadi
{
class ETMCalendar;
}

#include "pimdatasource.h"
class PimEventsPlugin : public CalendarEvents::CalendarEventsPlugin, public KCalendarCore::Calendar::CalendarObserver
{
    Q_OBJECT
    Q_INTERFACES(CalendarEvents::CalendarEventsPlugin)
    Q_PLUGIN_METADATA(IID "org.kde.CalendarEventsPlugin" FILE "pimeventsplugin.json")

public:
    explicit PimEventsPlugin(QObject *parent = nullptr);
    explicit PimEventsPlugin(PimDataSource *factory, QObject *parent = nullptr);
    ~PimEventsPlugin() override;

    // CalendarEvents::CalendarEventsPlugin
    void loadEventsForDateRange(const QDate &startDate, const QDate &endDate) override;

    // KCalendarCore::Calendar::CalendarObserver
    void calendarIncidenceChanged(const KCalendarCore::Incidence::Ptr &incidence) override;
    void calendarIncidenceAdded(const KCalendarCore::Incidence::Ptr &incidence) override;
    // Handle removal before it really happens otherwise we would not be able
    // to lookup corresponding Akonadi ID in ETMCalendar
    void calendarIncidenceAboutToBeDeleted(const KCalendarCore::Incidence::Ptr &incidence) override;

    /// Only for tests: the date the plugin treats as today.
    void setTodayForTesting(QDate today)
    {
        mTodayOverride = today;
    }

private:
    /// After an exception (RECURRENCE-ID) of a series was added, removes the
    /// occurrence it replaces; after it was deleted, shows that occurrence again.
    void updateOverriddenOccurrence(const QString &uid, const QDateTime &recurrenceId, bool exceptionAdded);

    [[nodiscard]] QDate today() const;
    /// Open, due before today and at most overdueDays() ago.
    [[nodiscard]] bool isOverdue(const KCalendarCore::Todo::Ptr &todo) const;
    /// Due before today within overdueDays(), whether completed or not.
    [[nodiscard]] bool isInOverdueWindow(const KCalendarCore::Todo::Ptr &todo) const;
    /// Removes the overdue copies the clock has and sends the current ones.
    void reloadOverdue();

    PimDataSource *const mDataSource;
    QDate mStart;
    QDate mEnd;
    QDate mTodayOverride;
    QSet<QString> mOverdueUids; // overdue copies the clock currently lists on today
    std::unique_ptr<PimDataSource> mOwnedDataSource; // demo source (not a QObject)
};
