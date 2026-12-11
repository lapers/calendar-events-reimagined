/*
 * SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#include "eventmodel.h"
#include "diagnostics.h"
#include "pimeventsplugin_debug.h"

#include <Akonadi/IncidenceChanger>

#include <Akonadi/AttributeFactory>
#include <Akonadi/CollectionColorAttribute>
#include <Akonadi/CollectionFetchJob>
#include <Akonadi/CollectionFetchScope>
#include <Akonadi/EntityDisplayAttribute>
#include <Akonadi/ItemFetchJob>
#include <Akonadi/ItemFetchScope>
#include <Akonadi/Monitor>

#include <KCalendarCore/Event>
#include <KCalendarCore/Todo>

#include <QSet>
#include <QTimer>

namespace
{
constexpr int ResolveDelayMs = 2000;
constexpr int ResolveRetryMs = 30000;

QString idList(const QList<qint64> &ids)
{
    QStringList parts;
    parts.reserve(ids.size());
    for (const auto id : ids) {
        parts << QString::number(id);
    }
    return parts.join(QLatin1Char(','));
}

QString describe(const Akonadi::Collection &col)
{
    const QString name = col.displayName().isEmpty() ? col.name() : col.displayName();
    return QStringLiteral("%1 (%2, resource %3)").arg(col.id()).arg(name, col.resource());
}

bool isCalendar(const Akonadi::Collection &col)
{
    const QStringList mimeTypes = col.contentMimeTypes();
    return mimeTypes.contains(KCalendarCore::Event::eventMimeType()) || mimeTypes.contains(KCalendarCore::Todo::todoMimeType());
}

void fetchCollectionAttributes(Akonadi::CollectionFetchScope &scope)
{
    scope.fetchAttribute<Akonadi::EntityDisplayAttribute>();
    scope.fetchAttribute<Akonadi::CollectionColorAttribute>();
}
}

EventModel::EventModel(QObject *parent)
    : Akonadi::CalendarBase(parent)
    , mResolveTimer(new QTimer(this))
{
    Akonadi::AttributeFactory::registerAttribute<Akonadi::CollectionColorAttribute>();

    mResolveTimer->setSingleShot(true);
    connect(mResolveTimer, &QTimer::timeout, this, &EventModel::resolveCollections);

    // Watches the collection tree, so a calendar that is created again (new id)
    // or removed is noticed while the plugin runs.
    mCollectionMonitor = new Akonadi::Monitor(this);
    mCollectionMonitor->setObjectName(QLatin1StringView("PlasmaEventModelCollectionMonitor"));
    mCollectionMonitor->setTypeMonitored(Akonadi::Monitor::Collections);
    mCollectionMonitor->setMimeTypeMonitored(KCalendarCore::Event::eventMimeType());
    mCollectionMonitor->setMimeTypeMonitored(KCalendarCore::Todo::todoMimeType());
    mCollectionMonitor->fetchCollection(true);
    fetchCollectionAttributes(mCollectionMonitor->collectionFetchScope());
    connect(mCollectionMonitor, &Akonadi::Monitor::collectionAdded, this, [this](const Akonadi::Collection &col) {
        scheduleResolve(QStringLiteral("collection %1 added").arg(col.id()));
    });
    connect(mCollectionMonitor, &Akonadi::Monitor::collectionRemoved, this, [this](const Akonadi::Collection &col) {
        scheduleResolve(QStringLiteral("collection %1 removed").arg(col.id()));
    });
    connect(mCollectionMonitor, qOverload<const Akonadi::Collection &>(&Akonadi::Monitor::collectionChanged), this, [this](const Akonadi::Collection &col) {
        auto it = std::find(mCols.begin(), mCols.end(), col);
        if (it == mCols.end()) {
            return;
        }
        *it = col;
        Diagnostics::breadcrumb(QStringLiteral("collection %1 changed").arg(describe(col)));
        Q_EMIT collectionsChanged();
    });
}

EventModel::~EventModel() = default;

void EventModel::createMonitor()
{
    if (mMonitor) {
        return;
    }

    mMonitor = new Akonadi::Monitor(this);
    mMonitor->setObjectName(QLatin1StringView("PlasmaEventModelMonitor"));
    mMonitor->itemFetchScope().fetchFullPayload(true);
    fetchCollectionAttributes(mMonitor->collectionFetchScope());
    mMonitor->fetchCollection(true);

    connect(mMonitor, &Akonadi::Monitor::itemAdded, this, [this](const Akonadi::Item &item) {
        Diagnostics::breadcrumb(QStringLiteral("item %1 added in collection %2").arg(item.id()).arg(item.parentCollection().id()));
        // This is super-ugly, but the only way how to insert into CalendarBase
        // without having direct access to CalendarBasePrivate.
        // changeId is luckily ignored by CalendarBase.
        Q_EMIT incidenceChanger() -> createFinished(0, item, Akonadi::IncidenceChanger::ResultCodeSuccess, QString());
    });
    connect(mMonitor, &Akonadi::Monitor::itemChanged, this, [this](const Akonadi::Item &item) {
        if (!item.hasPayload<KCalendarCore::Incidence::Ptr>()) {
            qCDebug(PIMEVENTSPLUGIN_LOG) << "Item" << item.id() << "has no payload!";
            return;
        }

        auto incidence = item.payload<KCalendarCore::Incidence::Ptr>();
        if (!incidence) {
            return; // HUH?!
        }
        Diagnostics::breadcrumb(QStringLiteral("item %1 changed (uid %2)").arg(item.id()).arg(incidence->uid()));
        const KCalendarCore::Incidence::Ptr oldIncidence = this->incidence(incidence->instanceIdentifier());
        if (!oldIncidence) {
            // Change for event we don't know about -> discard
            return;
        }

        // Unfortunately the plasma applet does not handle event moves
        // so we have to simulate via remove+add
        if (oldIncidence->allDay() != incidence->allDay() || oldIncidence->dtStart() != incidence->dtStart()
            || oldIncidence->dateTime(KCalendarCore::IncidenceBase::RoleEnd) != incidence->dateTime(KCalendarCore::IncidenceBase::RoleEnd)) {
            Q_EMIT incidenceChanger() -> deleteFinished(0, {item.id()}, Akonadi::IncidenceChanger::ResultCodeSuccess, QString());
            Q_EMIT incidenceChanger() -> createFinished(0, item, Akonadi::IncidenceChanger::ResultCodeSuccess, QString());
        } else {
            Q_EMIT incidenceChanger() -> modifyFinished(0, item, Akonadi::IncidenceChanger::ResultCodeSuccess, QString());
        }
    });
    connect(mMonitor, &Akonadi::Monitor::itemRemoved, this, [this](const Akonadi::Item &item) {
        Diagnostics::breadcrumb(QStringLiteral("item %1 removed").arg(item.id()));
        Q_EMIT incidenceChanger() -> deleteFinished(0, {item.id()}, Akonadi::IncidenceChanger::ResultCodeSuccess, QString());
    });
}

void EventModel::setConfiguredCalendars(const QList<qint64> &ids)
{
    mConfiguredIds = ids;
    Diagnostics::breadcrumb(QStringLiteral("configured calendars: %1").arg(idList(ids)));
    resolveCollections();
}

void EventModel::scheduleResolve(const QString &reason)
{
    Diagnostics::breadcrumb(QStringLiteral("resolve scheduled: %1").arg(reason));
    mResolveTimer->start(ResolveDelayMs);
}

void EventModel::resolveCollections()
{
    if (mResolveJob) {
        // A fetch is running; take the newest configuration once it is done.
        mResolveAgain = true;
        return;
    }

    auto job = new Akonadi::CollectionFetchJob(Akonadi::Collection::root(), Akonadi::CollectionFetchJob::Recursive, this);
    job->fetchScope().setContentMimeTypes({KCalendarCore::Event::eventMimeType(), KCalendarCore::Todo::todoMimeType()});
    job->fetchScope().setListFilter(Akonadi::CollectionFetchScope::NoFilter);
    fetchCollectionAttributes(job->fetchScope());
    mResolveJob = job;
    connect(job, &KJob::result, this, &EventModel::onCollectionsFetched);
}

void EventModel::onCollectionsFetched(KJob *job)
{
    mResolveJob = nullptr;
    if (job->error()) {
        ++mResolveFailures;
        Diagnostics::error(QStringLiteral("Listing Akonadi calendars failed (attempt %1, configured calendars %2): %3. Retrying in %4 s.")
                               .arg(mResolveFailures)
                               .arg(idList(mConfiguredIds), job->errorString())
                               .arg(ResolveRetryMs / 1000));
        mResolveTimer->start(ResolveRetryMs);
        return;
    }
    mResolveFailures = 0;

    QHash<qint64, Akonadi::Collection> existing;
    const auto fetched = static_cast<Akonadi::CollectionFetchJob *>(job)->collections();
    for (const auto &col : fetched) {
        if (isCalendar(col)) {
            existing.insert(col.id(), col);
        }
    }

    QList<Akonadi::Collection> wanted;
    QList<qint64> dead;
    for (const auto id : std::as_const(mConfiguredIds)) {
        const auto it = existing.constFind(id);
        if (it == existing.cend()) {
            dead << id;
        } else {
            wanted << *it;
        }
    }

    if (!dead.isEmpty()) {
        Diagnostics::warningOnce(QStringLiteral("dead:") + idList(dead),
                                 QStringLiteral("Configured calendars %1 do not exist in Akonadi (resource removed or created again?); ignoring them. "
                                                "Pick the calendars again in the clock settings to clean this up.")
                                     .arg(idList(dead)));
    }
    if (wanted.isEmpty() && !mConfiguredIds.isEmpty()) {
        wanted = existing.values();
        std::sort(wanted.begin(), wanted.end(), [](const auto &a, const auto &b) {
            return a.id() < b.id();
        });
        Diagnostics::warningOnce(QStringLiteral("fallback:") + idList(mConfiguredIds),
                                 QStringLiteral("None of the configured calendars %1 exists; showing all %2 calendars instead.")
                                     .arg(idList(mConfiguredIds))
                                     .arg(wanted.size()));
    }

    QSet<qint64> wantedIds;
    for (const auto &col : std::as_const(wanted)) {
        wantedIds.insert(col.id());
    }

    bool changed = false;
    const auto current = mCols;
    for (const auto &col : current) {
        if (!wantedIds.contains(col.id())) {
            removeCalendar(col);
            changed = true;
        }
    }
    QStringList shown;
    for (const auto &col : std::as_const(wanted)) {
        shown << describe(col);
        auto it = std::find(mCols.begin(), mCols.end(), col);
        if (it == mCols.end()) {
            addCalendar(col);
            changed = true;
        } else {
            *it = col; // fresh attributes
        }
    }

    qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << "Showing" << mCols.size() << "calendars:" << shown.join(QLatin1String("; "));
    if (changed) {
        Q_EMIT collectionsChanged();
    }

    if (mResolveAgain) {
        mResolveAgain = false;
        resolveCollections();
    }
}

void EventModel::addCalendar(const Akonadi::Collection &col)
{
    if (!mCols.contains(col)) {
        mCols.push_back(col);

        createMonitor();
        mMonitor->setCollectionMonitored(col, true);

        populateCollection(col);
    }
}

void EventModel::removeCalendar(const Akonadi::Collection &col)
{
    auto it = std::find(mCols.begin(), mCols.end(), col);
    if (it != mCols.end()) {
        mCols.erase(it);
        if (mMonitor) {
            mMonitor->setCollectionMonitored(col, false);
        }

        removeCollection(col);
    }
}

QList<Akonadi::Collection> EventModel::collections() const
{
    return mCols;
}

Akonadi::Collection EventModel::collection(qint64 id) const
{
    auto it = std::find(mCols.cbegin(), mCols.cend(), Akonadi::Collection(id));
    return it == mCols.cend() ? Akonadi::Collection(id) : *it;
}

void EventModel::populateCollection(const Akonadi::Collection &col)
{
    Diagnostics::breadcrumb(QStringLiteral("populating collection %1").arg(describe(col)));
    auto job = new Akonadi::ItemFetchJob(col, this);
    job->fetchScope().fetchFullPayload(true);
    job->fetchScope().setAncestorRetrieval(Akonadi::ItemFetchScope::Parent);
    job->setDeliveryOption(Akonadi::ItemFetchJob::EmitItemsInBatches);
    mFetchJobs.insert(col.id(), job);
    connect(job, &Akonadi::ItemFetchJob::itemsReceived, this, &EventModel::onItemsReceived);
    connect(job, &Akonadi::ItemFetchJob::result, job, [this, col](KJob *job) {
        mFetchJobs.remove(col.id());
        auto fetch = qobject_cast<Akonadi::ItemFetchJob *>(job);
        if (job->error()) {
            Diagnostics::error(QStringLiteral("Fetching items of collection %1 failed: %2").arg(describe(col), job->errorString()));
            return;
        }
        Diagnostics::breadcrumb(QStringLiteral("collection %1: %2 items").arg(col.id()).arg(fetch->count()));
        qCDebug(PIMEVENTSPLUGIN_LOG) << "Received" << fetch->count() << "events for collection" << col.id();
    });
}

void EventModel::onItemsReceived(const Akonadi::Item::List &items)
{
    qCDebug(PIMEVENTSPLUGIN_LOG) << "Batch: received" << items.count() << "items";
    for (const auto &item : items) {
        if (item.hasPayload<KCalendarCore::Incidence::Ptr>()) {
            Q_EMIT incidenceChanger() -> createFinished(0, item, Akonadi::IncidenceChanger::ResultCodeSuccess, QString());
        } else {
            qCDebug(PIMEVENTSPLUGIN_LOG) << "Item" << item.id() << "has no payload";
        }
    }
}

void EventModel::removeCollection(const Akonadi::Collection &col)
{
    if (KJob *job = mFetchJobs.take(col.id())) {
        disconnect(job, nullptr, this, nullptr);
        job->kill();
    }

    const auto items = this->items(col.id());
    Diagnostics::breadcrumb(QStringLiteral("removing %1 items of collection %2").arg(items.count()).arg(col.id()));
    if (items.isEmpty()) {
        return;
    }

    QList<Akonadi::Item::Id> ids;
    ids.reserve(items.size());
    std::transform(items.cbegin(), items.cend(), std::back_inserter(ids), std::mem_fn(&Akonadi::Item::id));

    Q_EMIT incidenceChanger() -> deleteFinished(0, ids, Akonadi::IncidenceChanger::ResultCodeSuccess, QString());
}

#include "moc_eventmodel.cpp"
