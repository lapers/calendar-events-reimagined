/*
    SPDX-FileCopyrightText: 2011-2013 Daniel Vrátil <dvratil@redhat.com>
    SPDX-FileCopyrightText: 2020 Igor Poboiko <igor.poboiko@gmail.com>

    SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "calendarhandler.h"
#include "defaultreminderattribute.h"
#include "googlecalendar_debug.h"
#include "googleresource.h"
#include "googlesettings.h"

#include <Akonadi/BlockAlarmsAttribute>
#include <Akonadi/CollectionColorAttribute>
#include <Akonadi/CollectionModifyJob>
#include <Akonadi/EntityDisplayAttribute>
#include <Akonadi/ItemFetchJob>
#include <Akonadi/ItemFetchScope>
#include <Akonadi/ItemModifyJob>

#include <KConfigGroup>
#include <KSharedConfig>

#include <KGAPI/Account>
#include <KGAPI/Calendar/Calendar>
#include <KGAPI/Calendar/CalendarCreateJob>
#include <KGAPI/Calendar/CalendarDeleteJob>
#include <KGAPI/Calendar/CalendarFetchJob>
#include <KGAPI/Calendar/CalendarModifyJob>
#include <KGAPI/Calendar/Event>
#include <KGAPI/Calendar/EventCreateJob>
#include <KGAPI/Calendar/EventDeleteJob>
#include <KGAPI/Calendar/EventFetchJob>
#include <KGAPI/Calendar/EventModifyJob>
#include <KGAPI/Calendar/EventMoveJob>
#include <KGAPI/Calendar/FreeBusyQueryJob>

#include <KCalendarCore/Calendar>
#include <KCalendarCore/FreeBusy>
#include <KCalendarCore/ICalFormat>
#include <calendar/eventmodifyjob.h>

using namespace KGAPI2;
using namespace Akonadi;

namespace
{
// Calendar Events Reimagined fix: calendars read in full once by a version
// that keeps cancelled occurrences (earlier versions lost them for good).
const QString fixGroup = QStringLiteral("PimEventsReimagined");
// Version 2: cancelled occurrences of series that are not stored here are
// skipped (version 1 stored them as empty entries on 1 January 2000).
const QString fixKey = QStringLiteral("cancelledOccurrencesKept2");

bool cancelledOccurrencesKept(const QString &calendarId)
{
    return KConfigGroup(KSharedConfig::openConfig(), fixGroup).readEntry(fixKey, QStringList()).contains(calendarId);
}

void markCancelledOccurrencesKept(const QString &calendarId)
{
    KConfigGroup group(KSharedConfig::openConfig(), fixGroup);
    QStringList ids = group.readEntry(fixKey, QStringList());
    if (!ids.contains(calendarId)) {
        ids << calendarId;
        group.writeEntry(fixKey, ids);
        group.sync();
    }
}
}

QString CalendarHandler::mimeType()
{
    return KCalendarCore::Event::eventMimeType();
}

bool CalendarHandler::canPerformTask(const Item &item)
{
    return GenericHandler::canPerformTask<KCalendarCore::Event::Ptr>(item);
}

bool CalendarHandler::canPerformTask(const Item::List &items)
{
    return GenericHandler::canPerformTask<KCalendarCore::Event::Ptr>(items);
}

void CalendarHandler::setupCollection(Collection &collection, const CalendarPtr &calendar)
{
    collection.setContentMimeTypes({mimeType()});
    collection.setName(calendar->uid());
    collection.setRemoteId(calendar->uid());
    if (calendar->editable()) {
        collection.setRights(Collection::CanChangeCollection | Collection::CanDeleteCollection | Collection::CanCreateItem | Collection::CanChangeItem
                             | Collection::CanDeleteItem);
    } else {
        collection.setRights(Collection::ReadOnly);
    }
    // TODO: for some reason, KOrganizer creates virtual collections
    // newCollection.setVirtual(false);
    // Setting icon
    auto attr = collection.attribute<EntityDisplayAttribute>(Collection::AddIfMissing);
    attr->setDisplayName(calendar->title());
    attr->setIconName(QStringLiteral("view-calendar"));
    // Setting color
    if (calendar->backgroundColor().isValid()) {
        auto colorAttr = collection.attribute<CollectionColorAttribute>(Collection::AddIfMissing);
        colorAttr->setColor(calendar->backgroundColor());
    }
    // Setting default reminders
    auto reminderAttr = collection.attribute<DefaultReminderAttribute>(Collection::AddIfMissing);
    reminderAttr->setReminders(calendar->defaultReminders());
    // Block email reminders, since Google sends them for us
    auto blockAlarms = collection.attribute<BlockAlarmsAttribute>(Collection::AddIfMissing);
    blockAlarms->blockAlarmType(KCalendarCore::Alarm::Audio, false);
    blockAlarms->blockAlarmType(KCalendarCore::Alarm::Display, false);
    blockAlarms->blockAlarmType(KCalendarCore::Alarm::Procedure, false);
}

void CalendarHandler::retrieveCollections(const Collection &rootCollection)
{
    m_iface->emitStatus(AgentBase::Running, i18nc("@info:status", "Retrieving calendars"));
    qCDebug(GOOGLE_CALENDAR_LOG) << "Retrieving calendars...";
    auto job = new CalendarFetchJob(m_settings->accountPtr(), this);
    connect(job, &CalendarFetchJob::finished, this, [this, rootCollection](KGAPI2::Job *job) {
        if (!m_iface->handleError(job)) {
            return;
        }
        qCDebug(GOOGLE_CALENDAR_LOG) << "Calendars retrieved";

        const ObjectsList calendars = qobject_cast<CalendarFetchJob *>(job)->items();
        Collection::List collections;
        collections.reserve(calendars.count());
        const QStringList activeCalendars = m_settings->calendars();
        for (const auto &object : calendars) {
            const CalendarPtr &calendar = object.dynamicCast<Calendar>();
            qCDebug(GOOGLE_CALENDAR_LOG) << " -" << calendar->title() << "(" << calendar->uid() << ")";
            if (!activeCalendars.contains(calendar->uid())) {
                qCDebug(GOOGLE_CALENDAR_LOG) << "Skipping, not subscribed";
                continue;
            }
            Collection collection;
            setupCollection(collection, calendar);
            collection.setParentCollection(rootCollection);
            collections << collection;
        }

        m_iface->collectionsRetrievedFromHandler(collections);
    });
}

void CalendarHandler::retrieveItems(const Collection &collection)
{
    qCDebug(GOOGLE_CALENDAR_LOG) << "Retrieving events for calendar" << collection.remoteId();
    QString syncToken = collection.remoteRevision();
    if (!syncToken.isEmpty() && !cancelledOccurrencesKept(collection.remoteId())) {
        qCInfo(GOOGLE_CALENDAR_LOG) << "Reading calendar" << collection.remoteId()
                                    << "in full once: earlier versions of this resource lost cancelled occurrences of recurring events";
        syncToken.clear();
    }
    auto job = new EventFetchJob(collection.remoteId(), m_settings->accountPtr(), this);
    if (!syncToken.isEmpty()) {
        qCDebug(GOOGLE_CALENDAR_LOG) << "Using sync token" << syncToken;
        job->setSyncToken(syncToken);
        job->setFetchDeleted(true);
    } else {
        // Cancelled occurrences of recurring events are needed in a full read
        // too; whole deleted events that come with them are skipped below.
        job->setFetchDeleted(true);
        if (!m_settings->eventsSince().isEmpty()) {
            const QDate date = QDate::fromString(m_settings->eventsSince(), Qt::ISODate);
            job->setTimeMin(QDateTime(date.startOfDay()).toSecsSinceEpoch());
        }
    }

    job->setProperty(COLLECTION_PROPERTY, QVariant::fromValue(collection));
    connect(job, &EventFetchJob::finished, this, &CalendarHandler::slotItemsRetrieved);

    m_iface->emitStatus(AgentBase::Running, i18nc("@info:status", "Retrieving events for calendar '%1'", collection.displayName()));
}

void CalendarHandler::slotItemsRetrieved(KGAPI2::Job *job)
{
    if (!m_iface->handleError(job)) {
        return;
    }
    Item::List changedItems, removedItems;
    auto collection = job->property(COLLECTION_PROPERTY).value<Collection>();
    auto attr = collection.attribute<DefaultReminderAttribute>();

    auto fetchJob = qobject_cast<EventFetchJob *>(job);
    const ObjectsList objects = fetchJob->items();
    const bool isIncremental = !fetchJob->syncToken().isEmpty() && !collection.remoteRevision().isEmpty()
        && cancelledOccurrencesKept(collection.remoteId());
    const QString nextSyncToken = fetchJob->syncToken();
    Item::List cancelledItems;
    qCDebug(GOOGLE_CALENDAR_LOG) << "Retrieved" << objects.count() << "events for calendar" << collection.remoteId();
    changedItems.reserve(objects.count());
    for (const ObjectPtr &object : objects) {
        const EventPtr event = object.dynamicCast<Event>();
        if (event->useDefaultReminders() && attr) {
            const KCalendarCore::Alarm::List alarms = attr->alarms(event.data());
            for (const KCalendarCore::Alarm::Ptr &alarm : alarms) {
                event->addAlarm(alarm);
            }
        }

        auto kcalEvent = event.dynamicCast<KCalendarCore::Event>();

        Item item;
        item.setMimeType(mimeType());
        item.setParentCollection(collection);
        item.setRemoteId(event->id());
        item.setRemoteRevision(event->etag());
        item.setPayload<KCalendarCore::Event::Ptr>(kcalEvent);
        for (const auto &category : kcalEvent->categories()) {
            if (!category.isEmpty()) {
                item.setTag(Tag(category));
            }
        }

        if (event->deleted() && event->hasRecurrenceId()) {
            // A cancelled occurrence of a recurring event. Google keeps it as a
            // cancelled exception "for the lifetime of the parent event"; so do
            // we. Removing it as an item (there is none) failed and lost it: the
            // occurrence stayed in the calendar as if planned.
            qCDebug(GOOGLE_CALENDAR_LOG) << " - cancelled occurrence" << event->uid() << event->recurrenceId();
            cancelledItems << item;
        } else if (event->deleted()) {
            qCDebug(GOOGLE_CALENDAR_LOG) << " - removed" << event->uid();
            removedItems << item;
        } else {
            qCDebug(GOOGLE_CALENDAR_LOG) << " - changed" << event->uid();
            changedItems << item;
        }
    }

    // The cancelled occurrences need what Google leaves out of them (title,
    // length), taken from the series; and removals are only sent for items
    // that exist here (an unknown one makes the whole removal fail). Both need
    // the items stored here: from the cache only, never from this resource.
    auto local = new ItemFetchJob(collection, this);
    local->fetchScope().fetchFullPayload(true);
    local->fetchScope().setCacheOnly(true);
    connect(local, &ItemFetchJob::result, this, [this, local, collection, changedItems, removedItems, cancelledItems, isIncremental, nextSyncToken]() mutable {
        Item::List localItems;
        if (local->error()) {
            qCWarning(GOOGLE_CALENDAR_LOG) << "Reading the stored events of calendar" << collection.remoteId()
                                           << "failed, cancelled occurrences may lack their title:" << local->errorString();
        } else {
            localItems = local->items();
        }
        QHash<QString, Item> localByRemoteId;
        QHash<QString, KCalendarCore::Event::Ptr> series; // UID -> the recurring event itself
        for (const Item &item : std::as_const(localItems)) {
            localByRemoteId.insert(item.remoteId(), item);
            if (item.hasPayload<KCalendarCore::Event::Ptr>()) {
                const auto ev = item.payload<KCalendarCore::Event::Ptr>();
                if (ev && !ev->hasRecurrenceId()) {
                    series.insert(ev->uid(), ev);
                }
            }
        }
        for (const Item &item : std::as_const(changedItems)) {
            const auto ev = item.payload<KCalendarCore::Event::Ptr>();
            if (ev && !ev->hasRecurrenceId()) {
                series.insert(ev->uid(), ev);
            }
        }

        int skipped = 0;
        for (Item &item : cancelledItems) {
            const auto ev = item.payload<KCalendarCore::Event::Ptr>();
            const auto master = series.value(ev->uid());
            if (!master) {
                // Nothing here to cancel (the series is older than "events since",
                // or gone): an entry of its own would only show up empty.
                qCDebug(GOOGLE_CALENDAR_LOG) << " - cancelled occurrence of a series not stored here, skipped:" << item.remoteId();
                ++skipped;
                continue;
            }
            // Google leaves the time out of a cancelled occurrence (libkgapi then
            // gives 1 January 2000): it is the occurrence's original start.
            ev->setDtStart(ev->recurrenceId());
            {
                if (ev->summary().isEmpty()) {
                    ev->setSummary(master->summary());
                }
                if (ev->location().isEmpty()) {
                    ev->setLocation(master->location());
                }
                ev->setAllDay(master->allDay());
                ev->setDtEnd(ev->dtStart().addSecs(master->dtStart().secsTo(master->dtEnd())));
            }
            ev->setStatus(KCalendarCore::Incidence::StatusCanceled);
            item.setPayload<KCalendarCore::Event::Ptr>(ev);
            changedItems << item;
        }

        Item::List removals;
        for (const Item &item : std::as_const(removedItems)) {
            const auto it = localByRemoteId.constFind(item.remoteId());
            if (it == localByRemoteId.cend()) {
                qCDebug(GOOGLE_CALENDAR_LOG) << " - not stored here, nothing to remove:" << item.remoteId();
                continue;
            }
            removals << *it;
            // A removed series takes its stored exceptions with it.
            if (it->hasPayload<KCalendarCore::Event::Ptr>()) {
                const auto ev = it->payload<KCalendarCore::Event::Ptr>();
                if (ev && !ev->hasRecurrenceId()) {
                    for (const Item &other : std::as_const(localItems)) {
                        if (other.id() != it->id() && other.hasPayload<KCalendarCore::Event::Ptr>()
                            && other.payload<KCalendarCore::Event::Ptr>()->uid() == ev->uid()) {
                            removals << other;
                        }
                    }
                }
            }
        }

        qCInfo(GOOGLE_CALENDAR_LOG) << "Calendar" << collection.remoteId() << (isIncremental ? "changes:" : "read in full:") << changedItems.count()
                                    << "changed," << cancelledItems.count() - skipped << "cancelled occurrences (" << skipped << "of series not stored here skipped),"
                                    << removals.count() << "removed";
        if (!isIncremental) {
            m_iface->itemsRetrieved(changedItems);
            markCancelledOccurrencesKept(collection.remoteId());
        } else {
            m_iface->itemsRetrievedIncremental(changedItems, removals);
        }
        qCDebug(GOOGLE_CALENDAR_LOG) << "Next sync token:" << nextSyncToken;
        collection.setRemoteRevision(nextSyncToken);
        new CollectionModifyJob(collection, this);

        emitReadyStatus();
    });
}

namespace
{

void copyTagsToCategories(const Tag::List &tags, EventPtr &event)
{
    QStringList categories;
    categories.reserve(tags.count());
    for (const Tag &tag : tags) {
        categories << tag.name();
    }
    event->setCategories(categories);
}

} // namespace

void CalendarHandler::itemAdded(const Item &item, const Collection &collection)
{
    m_iface->emitStatus(AgentBase::Running, i18nc("@info:status", "Adding event to calendar '%1'", collection.name()));
    qCDebug(GOOGLE_CALENDAR_LOG) << "Event added to calendar" << collection.remoteId();
    EventPtr event(new Event(*item.payload<KCalendarCore::Event::Ptr>()));
    copyTagsToCategories(item.tags(), event);

    auto job = new EventCreateJob(event, collection.remoteId(), m_settings->accountPtr(), this);
    job->setSendUpdates(SendUpdatesPolicy::None);
    connect(job, &EventCreateJob::finished, this, [this, item](KGAPI2::Job *job) {
        if (!m_iface->handleError(job)) {
            return;
        }
        Item newItem(item);
        const EventPtr event = qobject_cast<EventCreateJob *>(job)->items().first().dynamicCast<Event>();
        qCDebug(GOOGLE_CALENDAR_LOG) << "Event added";
        newItem.setRemoteId(event->id());
        newItem.setRemoteRevision(event->etag());
        newItem.setGid(event->uid());
        m_iface->itemChangeCommitted(newItem);
        newItem.setPayload<KCalendarCore::Event::Ptr>(event.dynamicCast<KCalendarCore::Event>());
        new ItemModifyJob(newItem, this);
        emitReadyStatus();
    });
}

void CalendarHandler::itemChanged(const Item &item, const QSet<QByteArray> & /*partIdentifiers*/)
{
    m_iface->emitStatus(AgentBase::Running, i18nc("@info:status", "Changing event in calendar '%1'", item.parentCollection().displayName()));
    qCDebug(GOOGLE_CALENDAR_LOG) << "Changing event" << item.remoteId() << item.tags();
    EventPtr event(new Event(*item.payload<KCalendarCore::Event::Ptr>()));
    copyTagsToCategories(item.tags(), event);
    auto job = new EventModifyJob(event, item.parentCollection().remoteId(), m_settings->accountPtr(), this);
    job->setSendUpdates(SendUpdatesPolicy::None);
    job->setProperty(ITEM_PROPERTY, QVariant::fromValue(item));
    connect(job, &EventModifyJob::finished, this, &CalendarHandler::slotGenericJobFinished);
}

void CalendarHandler::itemsRemoved(const Item::List &items)
{
    m_iface->emitStatus(AgentBase::Running, i18ncp("@info:status", "Removing %1 event", "Removing %1 events", items.count()));
    QStringList eventIds;
    eventIds.reserve(items.count());
    std::transform(items.cbegin(), items.cend(), std::back_inserter(eventIds), [](const Item &item) {
        return item.remoteId();
    });
    qCDebug(GOOGLE_CALENDAR_LOG) << "Removing events:" << eventIds;
    auto job = new EventDeleteJob(eventIds, items.first().parentCollection().remoteId(), m_settings->accountPtr(), this);
    job->setProperty(ITEMS_PROPERTY, QVariant::fromValue(items));
    connect(job, &EventDeleteJob::finished, this, &CalendarHandler::slotGenericJobFinished);
}

void CalendarHandler::itemsMoved(const Item::List &items, const Collection &collectionSource, const Collection &collectionDestination)
{
    m_iface->emitStatus(AgentBase::Running,
                        i18ncp("@info:status",
                               "Moving %1 event from calendar '%2' to calendar '%3'",
                               "Moving %1 events from calendar '%2' to calendar '%3'",
                               items.count(),
                               collectionSource.displayName(),
                               collectionDestination.displayName()));
    QStringList eventIds;
    eventIds.reserve(items.count());
    std::transform(items.cbegin(), items.cend(), std::back_inserter(eventIds), [](const Item &item) {
        return item.remoteId();
    });
    qCDebug(GOOGLE_CALENDAR_LOG) << "Moving events" << eventIds << "from" << collectionSource.remoteId() << "to" << collectionDestination.remoteId();
    auto job = new EventMoveJob(eventIds, collectionSource.remoteId(), collectionDestination.remoteId(), m_settings->accountPtr(), this);
    job->setProperty(ITEMS_PROPERTY, QVariant::fromValue(items));
    connect(job, &EventMoveJob::finished, this, &CalendarHandler::slotGenericJobFinished);
}

class BatchTagChangeJob : public KJob
{
public:
    explicit BatchTagChangeJob(const Item::List &items, const KGAPI2::AccountPtr &account, QObject *parent = nullptr)
        : KJob(parent)
        , mItems(items)
        , mAccount(account)
    {
    }

    void start() override
    {
        for (const auto &item : std::as_const(mItems)) {
            EventPtr event(new Event(*item.payload<KCalendarCore::Event::Ptr>()));
            copyTagsToCategories(item.tags(), event);
            auto job = new EventModifyJob(event, item.parentCollection().remoteId(), mAccount, this);
            connect(job, &EventModifyJob::finished, this, &BatchTagChangeJob::slotJobFinished);
            mJobs.push_back(job);
        }

        if (mJobs.empty()) {
            emitResult();
        }
    }

private Q_SLOTS:
    void slotJobFinished(KGAPI2::Job *job)
    {
        if (job->error()) {
            qCWarning(GOOGLE_CALENDAR_LOG) << "Failed to modify event:" << job->errorString();
            setError(job->error());
            setErrorText(job->errorString());
            // don't emit result, continue wit the remaining jobs
        }

        mJobs.removeOne(job);
        if (mJobs.empty()) {
            emitResult();
        }
    }

private:
    Item::List mItems;
    KGAPI2::AccountPtr mAccount;
    QList<KGAPI2::Job *> mJobs;
};

void CalendarHandler::itemsTagsChanged(const Item::List &items, const QSet<Tag> &addedTags, const QSet<Tag> &removedTags)
{
    Q_UNUSED(addedTags);
    Q_UNUSED(removedTags);
    m_iface->emitStatus(AgentBase::Running, i18nc("@info:status", "Changing events tags"));
    auto job = new BatchTagChangeJob(items, m_settings->accountPtr(), this);
    connect(job, &KJob::result, this, [this, items](KJob *job) {
        if (job->error()) {
            m_iface->cancelTask(i18n("Failed to change tags on events"));
            return;
        }

        qCDebug(GOOGLE_CALENDAR_LOG) << "Items changes committed";
        m_iface->itemsChangesCommitted(items);
    });
    job->start();
}

void CalendarHandler::collectionAdded(const Collection &collection, const Collection & /*parent*/)
{
    m_iface->emitStatus(AgentBase::Running, i18nc("@info:status", "Creating calendar '%1'", collection.displayName()));
    qCDebug(GOOGLE_CALENDAR_LOG) << "Adding calendar" << collection.displayName();
    CalendarPtr calendar(new Calendar());
    calendar->setTitle(collection.displayName());
    calendar->setEditable(true);

    auto job = new CalendarCreateJob(calendar, m_settings->accountPtr(), this);
    connect(job, &CalendarCreateJob::finished, this, [this, collection](KGAPI2::Job *job) {
        if (!m_iface->handleError(job)) {
            return;
        }
        CalendarPtr calendar = qobject_cast<CalendarCreateJob *>(job)->items().first().dynamicCast<Calendar>();
        qCDebug(GOOGLE_CALENDAR_LOG) << "Created calendar" << calendar->uid();
        // Enable newly added calendar in settings, otherwise user won't see it
        m_settings->addCalendar(calendar->uid());
        // TODO: the calendar returned by google is almost empty, i.e. it's not "editable",
        // does not contain the color, etc
        calendar->setEditable(true);
        // Populate remoteId & other stuff
        Collection newCollection(collection);
        setupCollection(newCollection, calendar);
        m_iface->collectionChangeCommitted(newCollection);
        emitReadyStatus();
    });
}

void CalendarHandler::collectionChanged(const Collection &collection)
{
    m_iface->emitStatus(AgentBase::Running, i18nc("@info:status", "Changing calendar '%1'", collection.displayName()));
    qCDebug(GOOGLE_CALENDAR_LOG) << "Changing calendar" << collection.remoteId();
    CalendarPtr calendar(new Calendar());
    calendar->setUid(collection.remoteId());
    calendar->setTitle(collection.displayName());
    calendar->setEditable(true);
    auto job = new CalendarModifyJob(calendar, m_settings->accountPtr(), this);
    job->setProperty(COLLECTION_PROPERTY, QVariant::fromValue(collection));
    connect(job, &CalendarModifyJob::finished, this, &CalendarHandler::slotGenericJobFinished);
}

void CalendarHandler::collectionRemoved(const Collection &collection)
{
    m_iface->emitStatus(AgentBase::Running, i18nc("@info:status", "Removing calendar '%1'", collection.displayName()));
    qCDebug(GOOGLE_CALENDAR_LOG) << "Removing calendar" << collection.remoteId();
    auto job = new CalendarDeleteJob(collection.remoteId(), m_settings->accountPtr(), this);
    job->setProperty(COLLECTION_PROPERTY, QVariant::fromValue(collection));
    connect(job, &CalendarDeleteJob::finished, this, &CalendarHandler::slotGenericJobFinished);
}

/**
 * FreeBusy
 */
FreeBusyHandler::FreeBusyHandler(GoogleResourceStateInterface *iface, GoogleSettings *settings)
    : m_iface(iface)
    , m_settings(settings)
{
}

QDateTime FreeBusyHandler::lastCacheUpdate() const
{
    return {};
}

void FreeBusyHandler::canHandleFreeBusy(const QString &email)
{
    if (m_iface->canPerformTask()) {
        m_iface->handlesFreeBusy(email, false);
        return;
    }

    auto job = new FreeBusyQueryJob(email, QDateTime::currentDateTimeUtc(), QDateTime::currentDateTimeUtc().addSecs(3600), m_settings->accountPtr(), this);
    connect(job, &FreeBusyQueryJob::finished, this, [this](KGAPI2::Job *job) {
        auto queryJob = qobject_cast<FreeBusyQueryJob *>(job);
        if (!m_iface->handleError(job, false)) {
            m_iface->handlesFreeBusy(queryJob->id(), false);
            return;
        }
        m_iface->handlesFreeBusy(queryJob->id(), true);
    });
}

void FreeBusyHandler::retrieveFreeBusy(const QString &email, const QDateTime &start, const QDateTime &end)
{
    if (m_iface->canPerformTask()) {
        m_iface->freeBusyRetrieved(email, QString(), false, QString());
        return;
    }

    auto job = new FreeBusyQueryJob(email, start, end, m_settings->accountPtr(), this);
    connect(job, &FreeBusyQueryJob::finished, this, [this](KGAPI2::Job *job) {
        auto queryJob = qobject_cast<FreeBusyQueryJob *>(job);

        if (!m_iface->handleError(job, false)) {
            m_iface->freeBusyRetrieved(queryJob->id(), QString(), false, QString());
            return;
        }

        KCalendarCore::FreeBusy::Ptr fb(new KCalendarCore::FreeBusy);
        fb->setUid(QStringLiteral("%1%2@google.com").arg(QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMddTHHmmssZ"))));
        fb->setOrganizer(job->account()->accountName());
        fb->addAttendee(KCalendarCore::Attendee(QString(), queryJob->id()));
        // FIXME: is it really sort?
        fb->setDateTime(QDateTime::currentDateTimeUtc(), KCalendarCore::IncidenceBase::RoleSort);
        const auto ranges = queryJob->busy();
        for (const auto &range : ranges) {
            fb->addPeriod(range.busyStart, range.busyEnd);
        }

        KCalendarCore::ICalFormat format;
        const QString fbStr = format.createScheduleMessage(fb, KCalendarCore::iTIPRequest);

        m_iface->freeBusyRetrieved(queryJob->id(), fbStr, true, QString());
    });
}

#include "moc_calendarhandler.cpp"
