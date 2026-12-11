/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "demopimdatasource.h"
#include "diagnostics.h"
#include "pimeventsplugin_debug.h"

#include <KCalendarCore/FileStorage>

#include <QTimeZone>

DemoPimDataSource::DemoPimDataSource(const QString &icsPath)
    : mCalendar(new KCalendarCore::MemoryCalendar(QTimeZone::systemTimeZone()))
{
    KCalendarCore::FileStorage storage(mCalendar, icsPath);
    if (!storage.load()) {
        Diagnostics::error(QStringLiteral("Demo mode: loading %1 failed; the calendar stays empty").arg(icsPath));
        return;
    }
    qint64 id = 1;
    const auto incidences = mCalendar->incidences();
    for (const auto &incidence : incidences) {
        mIds.insert(incidence.data(), id++);
    }
    qCWarning(PIMEVENTSPLUGIN_LOG).noquote() << "Demo mode: showing" << mIds.size() << "entries from" << icsPath << "instead of Akonadi";
}

DemoPimDataSource::~DemoPimDataSource() = default;

KCalendarCore::Calendar *DemoPimDataSource::calendar() const
{
    return mCalendar.data();
}

qint64 DemoPimDataSource::akonadiIdForIncidence(const KCalendarCore::Incidence::Ptr &incidence) const
{
    return mIds.value(incidence.data(), -1);
}

QString DemoPimDataSource::calendarColorForIncidence(const KCalendarCore::Incidence::Ptr &incidence) const
{
    const QString color = incidence->nonKDECustomProperty("X-DEMO-COLOR");
    return color.isEmpty() ? QStringLiteral("#3daee9") : color;
}
