/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "demopimdatasource.h"
#include "diagnostics.h"
#include "pimeventsplugin_debug.h"
#include "taskregistry.h"

#include <KCalendarCore/FileStorage>

#include <QCoreApplication>
#include <QTimeZone>
#include <QVariantMap>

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
    // The calendars named in the file (X-DEMO-CALENDAR), for the quick-add
    // and calendar pickers; ids from 1001 so they differ from entry ids.
    QMap<QString, QVariantMap> calendars;
    for (const auto &incidence : incidences) {
        mIds.insert(incidence.data(), id++);
        const QString name = incidence->nonKDECustomProperty("X-DEMO-CALENDAR");
        if (name.isEmpty()) {
            continue;
        }
        QVariantMap &cal = calendars[name];
        if (cal.isEmpty()) {
            cal = {{QStringLiteral("id"), qint64(1001 + calendars.size() - 1)},
                   {QStringLiteral("name"), name},
                   {QStringLiteral("color"), calendarColorForIncidence(incidence)},
                   {QStringLiteral("events"), true},
                   {QStringLiteral("tasks"), true}};
        }
    }
    if (qApp) {
        QVariantList list;
        for (const auto &cal : std::as_const(calendars)) {
            list << cal;
        }
        qApp->setProperty(TaskRegistry::calendarsPropertyName(), list);
    }
    qCInfo(PIMEVENTSPLUGIN_LOG) << "Demo mode: calendars" << calendars.keys();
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
