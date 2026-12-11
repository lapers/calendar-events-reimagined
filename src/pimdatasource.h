/*
 * SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#pragma once

#include <KCalendarCore/Incidence>

namespace KCalendarCore
{
class Calendar;
}

class PimDataSource
{
public:
    virtual ~PimDataSource() = default;

    virtual KCalendarCore::Calendar *calendar() const = 0;
    virtual qint64 akonadiIdForIncidence(const KCalendarCore::Incidence::Ptr &incidence) const = 0;
    virtual QString calendarColorForIncidence(const KCalendarCore::Incidence::Ptr &incidence) const = 0;

    /// Open tasks overdue by at most this many days are also listed on
    /// today; 0 turns this off. Setting [PIMEventsPlugin] overdueDays.
    virtual int overdueDays() const
    {
        return DefaultOverdueDays;
    }

    static constexpr int DefaultOverdueDays = 7;
};
