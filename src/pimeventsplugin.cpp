/*
 * SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#include "pimeventsplugin.h"
#include "akonadipimdatasource.h"
#include "demopimdatasource.h"
#include "diagnostics.h"
#include "eventdatavisitor.h"
#include "pimeventsplugin_debug.h"
#include "settingschangenotifier.h"

#include <kcalendarcore_version.h>

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTimer>

namespace
{
// The fork ships a copy of the digital clock's package in
// ~/.local/share/plasma/plasmoids (task checkboxes), made from the system
// clock whose CalendarView.qml hash it records. After a Plasma upgrade that
// copy is out of date; say so in the log.
void checkClockCopy()
{
    const QStringList files = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, QStringLiteral("plasma/plasmoids/org.kde.plasma.digitalclock/metadata.json"));
    QString basedOn;
    QString systemHash;
    for (const QString &file : files) {
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly)) {
            continue;
        }
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        if (root.contains(QLatin1String("X-Reimagined-BasedOnSha256"))) {
            basedOn = root.value(QLatin1String("X-Reimagined-BasedOnSha256")).toString();
            continue;
        }
        QFile view(QFileInfo(file).absolutePath() + QStringLiteral("/contents/ui/CalendarView.qml"));
        if (systemHash.isEmpty() && view.open(QIODevice::ReadOnly)) {
            systemHash = QString::fromLatin1(QCryptographicHash::hash(view.readAll(), QCryptographicHash::Sha256).toHex());
        }
    }
    if (basedOn.isEmpty()) {
        qCInfo(PIMEVENTSPLUGIN_LOG) << "No fork copy of the digital clock installed; the clock shows the stock event list";
    } else if (basedOn != systemHash) {
        qCWarning(PIMEVENTSPLUGIN_LOG).noquote() << "The fork's copy of the digital clock was made from another version of the system clock (Plasma upgraded?)."
                                                 << "Run scripts/install.sh of calendar-events-reimagined again to refresh it.";
    } else {
        qCInfo(PIMEVENTSPLUGIN_LOG) << "Fork copy of the digital clock matches the system clock";
    }
}
}

namespace
{
PimDataSource *createDataSource()
{
    const QString demo = qEnvironmentVariable("PIMEVENTS_REIMAGINED_DEMO");
    if (!demo.isEmpty()) {
        return new DemoPimDataSource(demo);
    }
    return new AkonadiPimDataSource();
}
}

PimEventsPlugin::PimEventsPlugin(QObject *parent)
    : PimEventsPlugin(createDataSource(), parent)
{
    if (auto akonadi = dynamic_cast<AkonadiPimDataSource *>(mDataSource)) {
        akonadi->setParent(this);
    } else {
        mOwnedDataSource.reset(mDataSource);
    }
}

PimEventsPlugin::PimEventsPlugin(PimDataSource *dataSource, QObject *parent)
    : CalendarEvents::CalendarEventsPlugin(parent)
    , mDataSource(dataSource)
{
    qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << "Calendar Events Reimagined" << PIMEVENTS_VERSION << QStringLiteral("(git %1) activated; Qt").arg(QStringLiteral(PIMEVENTS_GIT_REVISION))
                                          << qVersion() << "; KCalendarCore built against" << QStringLiteral(KCALENDARCORE_VERSION_STRING);

    dataSource->calendar()->registerObserver(this);
    checkClockCopy();

    // The overdue window may have changed; calendar changes arrive through
    // the calendar observer.
    connect(SettingsChangeNotifier::self(), &SettingsChangeNotifier::settingsChanged, this, [this]() {
        QTimer::singleShot(0, this, &PimEventsPlugin::reloadOverdue);
    });
}

PimEventsPlugin::~PimEventsPlugin()
{
    qCDebug(PIMEVENTSPLUGIN_LOG) << "PIM Events Plugin deactivated";
}

void PimEventsPlugin::loadEventsForDateRange(const QDate &startDate, const QDate &endDate)
{
    mStart = startDate;
    mEnd = endDate;

    int eventsCount = 0;
    int eventDataCount = 0;
    {
        EventDataVisitor visitor(mDataSource, startDate, endDate);
        const KCalendarCore::Event::List events = mDataSource->calendar()->events(startDate, endDate);
        eventsCount = events.count();
        if (visitor.act(events)) {
            eventDataCount = visitor.results().count();
            Q_EMIT dataReady(visitor.results());
        }
    }

    int todosCount = 0;
    int todoDataCount = 0;
    {
        EventDataVisitor visitor(mDataSource, startDate, endDate);
        const KCalendarCore::Todo::List todos = mDataSource->calendar()->todos(startDate, endDate);
        todosCount = todos.count();
        if (visitor.act(todos)) {
            todoDataCount = visitor.results().count();
            Q_EMIT dataReady(visitor.results());
        }
    }
    mOverdueUids.clear(); // the clock dropped everything before asking for this range
    reloadOverdue();

    qCDebug(PIMEVENTSPLUGIN_LOG) << "Range:" << startDate.toString(Qt::ISODate) << "-" << endDate.toString(Qt::ISODate) << "Events:" << eventsCount
                                 << "EventData:" << eventDataCount << "Todos:" << todosCount << "TodoData:" << todoDataCount;
}

void PimEventsPlugin::calendarIncidenceAdded(const KCalendarCore::Incidence::Ptr &incidence)
{
    if (!mStart.isValid() || !mEnd.isValid()) {
        // Don't bother with changes that happen before the applet starts populating data
        return;
    }
    EventDataVisitor visitor(mDataSource, mStart, mEnd);
    if (visitor.act(incidence)) {
        Q_EMIT dataReady(visitor.results());
    }
    if (incidence->type() == KCalendarCore::IncidenceBase::TypeTodo) {
        const auto todo = incidence.staticCast<KCalendarCore::Todo>();
        if (isOverdue(todo)) {
            EventDataVisitor overdue(mDataSource, mStart, mEnd);
            overdue.addOverdue(todo, today());
            mOverdueUids.insert(EventDataIdVisitor(mDataSource, mStart, mEnd).overdueUid(todo));
            Q_EMIT dataReady(overdue.results());
        }
    }
    if (incidence->hasRecurrenceId()) {
        // An exception arrived after its series: drop the occurrence it replaces.
        updateOverriddenOccurrence(incidence->uid(), incidence->recurrenceId(), true);
    }
}

void PimEventsPlugin::calendarIncidenceChanged(const KCalendarCore::Incidence::Ptr &incidence)
{
    if (!mStart.isValid() || !mEnd.isValid()) {
        return;
    }
    EventDataVisitor visitor(mDataSource, mStart, mEnd);
    if (visitor.act(incidence)) {
        for (const auto &ed : visitor.results()) {
            Q_EMIT eventModified(ed);
        }
    }
    if (incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return;
    }
    // A task ticked off from the overdue list stays there, struck through,
    // until the list is loaded again; one that became overdue is added.
    const auto todo = incidence.staticCast<KCalendarCore::Todo>();
    const QString overdueUid = EventDataIdVisitor(mDataSource, mStart, mEnd).overdueUid(todo);
    EventDataVisitor overdue(mDataSource, mStart, mEnd);
    overdue.addOverdue(todo, today());
    if (mOverdueUids.contains(overdueUid)) {
        if (isInOverdueWindow(todo)) {
            for (const auto &ed : overdue.results()) {
                Q_EMIT eventModified(ed);
            }
        } else {
            mOverdueUids.remove(overdueUid);
            Q_EMIT eventRemoved(overdueUid);
        }
    } else if (isOverdue(todo)) {
        mOverdueUids.insert(overdueUid);
        Q_EMIT dataReady(overdue.results());
    }
}

void PimEventsPlugin::calendarIncidenceAboutToBeDeleted(const KCalendarCore::Incidence::Ptr &incidence)
{
    if (!mStart.isValid() || !mEnd.isValid()) {
        return;
    }
    EventDataIdVisitor visitor(mDataSource, mStart, mEnd);
    if (visitor.act(incidence)) {
        for (const QString &uid : visitor.results()) {
            mOverdueUids.remove(uid);
            Q_EMIT eventRemoved(uid);
        }
    }
    if (incidence->hasRecurrenceId()) {
        // Once the exception is gone, the occurrence it replaced shows again.
        const QString uid = incidence->uid();
        const QDateTime recurrenceId = incidence->recurrenceId();
        QTimer::singleShot(0, this, [this, uid, recurrenceId]() {
            updateOverriddenOccurrence(uid, recurrenceId, false);
        });
    }
}

QDate PimEventsPlugin::today() const
{
    return mTodayOverride.isValid() ? mTodayOverride : QDate::currentDate();
}

bool PimEventsPlugin::isInOverdueWindow(const KCalendarCore::Todo::Ptr &todo) const
{
    const int days = mDataSource->overdueDays();
    // A recurring task is listed on its next occurrence instead.
    if (days <= 0 || !todo->hasDueDate() || todo->recurs()) {
        return false;
    }
    const QDate due = todo->allDay() ? todo->dtDue().date() : todo->dtDue().toLocalTime().date();
    return due < today() && due >= today().addDays(-days);
}

bool PimEventsPlugin::isOverdue(const KCalendarCore::Todo::Ptr &todo) const
{
    return !todo->isCompleted() && isInOverdueWindow(todo);
}

void PimEventsPlugin::reloadOverdue()
{
    if (!mStart.isValid() || !mEnd.isValid()) {
        return;
    }
    for (const QString &uid : std::as_const(mOverdueUids)) {
        Q_EMIT eventRemoved(uid);
    }
    mOverdueUids.clear();

    const QDate day = today();
    if (day < mStart || day > mEnd) {
        return;
    }
    EventDataVisitor visitor(mDataSource, mStart, mEnd);
    const EventDataIdVisitor ids(mDataSource, mStart, mEnd);
    const KCalendarCore::Todo::List todos = mDataSource->calendar()->todos();
    for (const auto &todo : todos) {
        if (isOverdue(todo)) {
            visitor.addOverdue(todo, day);
            mOverdueUids.insert(ids.overdueUid(todo));
        }
    }
    Diagnostics::breadcrumb(QStringLiteral("overdue tasks on %1: %2 (window %3 days)").arg(day.toString(Qt::ISODate)).arg(mOverdueUids.size()).arg(mDataSource->overdueDays()));
    if (!visitor.results().isEmpty()) {
        Q_EMIT dataReady(visitor.results());
    }
}

void PimEventsPlugin::updateOverriddenOccurrence(const QString &uid, const QDateTime &recurrenceId, bool exceptionAdded)
{
    if (!mStart.isValid() || !mEnd.isValid() || !recurrenceId.isValid()) {
        return;
    }
    if (recurrenceId.date() < mStart.addDays(-1) || recurrenceId.date() > mEnd.addDays(1)) {
        return;
    }
    const KCalendarCore::Incidence::Ptr series = mDataSource->calendar()->incidence(uid);
    if (!series || !series->recurs()) {
        return;
    }

    // The occurrence as the series itself computes it, so the UID matches the
    // one EventDataVisitor generated.
    const QDateTime occurrence = series->recurrence()->getNextDateTime(recurrenceId.addSecs(-1));
    const bool sameOccurrence = series->allDay() ? occurrence.date() == recurrenceId.date() : occurrence == recurrenceId;
    if (!occurrence.isValid() || !sameOccurrence) {
        Diagnostics::breadcrumb(QStringLiteral("exception %1 @ %2 matches no occurrence of its series").arg(uid, recurrenceId.toString(Qt::ISODate)));
        return;
    }

    EventDataIdVisitor idVisitor(mDataSource, mStart, mEnd);
    const QString occurrenceUid = idVisitor.occurrenceUid(series, occurrence);
    Diagnostics::breadcrumb(QStringLiteral("exception %1 %2: occurrence %3").arg(exceptionAdded ? QStringLiteral("added") : QStringLiteral("removed"), uid, occurrenceUid));
    if (exceptionAdded) {
        Q_EMIT eventRemoved(occurrenceUid);
        return;
    }

    EventDataVisitor visitor(mDataSource, occurrence.toLocalTime().date(), occurrence.toLocalTime().date());
    if (!visitor.act(series)) {
        return;
    }
    QMultiHash<QDate, CalendarEvents::EventData> restored;
    for (auto it = visitor.results().cbegin(); it != visitor.results().cend(); ++it) {
        if (it.value().uid() == occurrenceUid) {
            restored.insert(it.key(), it.value());
        }
    }
    if (!restored.isEmpty()) {
        Q_EMIT dataReady(restored);
    }
}

#include "moc_pimeventsplugin.cpp"
