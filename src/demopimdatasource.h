/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "pimdatasource.h"

#include <KCalendarCore/MemoryCalendar>

#include <QHash>

/**
 * Data from an iCalendar file instead of Akonadi, for screenshots and demos:
 * set PIMEVENTS_REIMAGINED_DEMO=/path/to/file.ics for plasmashell. Entry
 * colours come from an X-DEMO-COLOR property. Changes from the popup fail
 * (there is no Akonadi item behind an entry).
 */
class DemoPimDataSource : public PimDataSource
{
public:
    explicit DemoPimDataSource(const QString &icsPath);
    ~DemoPimDataSource() override;

    [[nodiscard]] KCalendarCore::Calendar *calendar() const override;
    [[nodiscard]] qint64 akonadiIdForIncidence(const KCalendarCore::Incidence::Ptr &incidence) const override;
    [[nodiscard]] QString calendarColorForIncidence(const KCalendarCore::Incidence::Ptr &incidence) const override;

private:
    KCalendarCore::MemoryCalendar::Ptr mCalendar;
    QHash<const KCalendarCore::Incidence *, qint64> mIds;
};
