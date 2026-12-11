/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "taskactions.h"
#include "diagnostics.h"
#include "itemedits.h"
#include "pimeventsplugin_debug.h"
#include "settingschangenotifier.h"
#include "taskregistry.h"

#include <KCalendarCore/Todo>

#include <Akonadi/ItemCreateJob>
#include <Akonadi/ItemDeleteJob>
#include <Akonadi/ItemFetchJob>
#include <Akonadi/ItemFetchScope>
#include <Akonadi/ItemModifyJob>
#include <Akonadi/ItemMoveJob>

#include <KConfigGroup>
#include <KSharedConfig>

#include <QCoreApplication>
#include <QProcess>

TaskActions::TaskActions(QObject *parent)
    : QObject(parent)
{
    connect(SettingsChangeNotifier::self(), &SettingsChangeNotifier::settingsChanged, this, &TaskActions::defaultDayViewChanged);
}

int TaskActions::kind(const QString &title, const QDateTime &end) const
{
    return TaskRegistry::find(title, end).kind;
}

bool TaskActions::isRecurring(const QString &title, const QDateTime &end) const
{
    return TaskRegistry::find(title, end).recurring;
}

QVariantList TaskActions::calendars(int kind) const
{
    QVariantList out;
    const QVariantList all = qApp ? qApp->property(TaskRegistry::calendarsPropertyName()).toList() : QVariantList();
    for (const QVariant &v : all) {
        const QVariantMap cal = v.toMap();
        if ((kind == TaskRegistry::Task && cal.value(QStringLiteral("tasks")).toBool()) || (kind == TaskRegistry::Event && cal.value(QStringLiteral("events")).toBool())) {
            out << cal;
        }
    }
    return out;
}

QString TaskActions::defaultDayView() const
{
    const KConfigGroup group(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin"));
    return group.readEntry("dayView", QStringLiteral("list")) == QLatin1String("timeline") ? QStringLiteral("timeline") : QStringLiteral("list");
}

bool TaskActions::muteRecurring() const
{
    return KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin")).readEntry("muteRecurring", true);
}

bool TaskActions::showNext() const
{
    return KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin")).readEntry("showNext", false);
}

QString TaskActions::demoState() const
{
    return qEnvironmentVariable("PIMEVENTS_REIMAGINED_DEMO_STATE");
}

QString TaskActions::demoShot() const
{
    return qEnvironmentVariable("PIMEVENTS_REIMAGINED_DEMO_SHOT");
}

bool TaskActions::canUndo() const
{
    return bool(mUndo);
}

void TaskActions::setUndo(std::function<void()> undo, const QString &title)
{
    mUndo = std::move(undo);
    mUndoTitle = title;
    Q_EMIT canUndoChanged();
}

void TaskActions::withItem(qint64 itemId, const QString &title, const QString &what, const std::function<void(const Akonadi::Item &)> &use)
{
    auto fetch = new Akonadi::ItemFetchJob(Akonadi::Item(itemId), this);
    fetch->fetchScope().fetchFullPayload(true);
    fetch->fetchScope().setAncestorRetrieval(Akonadi::ItemFetchScope::Parent);
    connect(fetch, &KJob::result, this, [this, fetch, itemId, title, what, use](KJob *) {
        if (fetch->error() || fetch->items().isEmpty()) {
            const QString reason = fetch->error() ? fetch->errorString() : QStringLiteral("item not found");
            Diagnostics::error(what + QStringLiteral(" failed: fetching item %1: %2").arg(itemId).arg(reason));
            Q_EMIT failed(title, reason);
            return;
        }
        use(fetch->items().constFirst());
    });
}

void TaskActions::save(Akonadi::Item item, const KCalendarCore::Incidence::Ptr &incidence, const QString &title, const QString &what)
{
    item.setPayload<KCalendarCore::Incidence::Ptr>(incidence);
    auto job = new Akonadi::ItemModifyJob(item, this);
    connect(job, &KJob::result, this, [this, job, itemId = item.id(), uid = incidence->uid(), title, what](KJob *) {
        if (job->error()) {
            Diagnostics::error(what + QStringLiteral(" failed: saving item %1 (UID %2): %3").arg(itemId).arg(uid, job->errorString()));
            Q_EMIT failed(title, job->errorString());
            return;
        }
        qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << what << "done, item" << itemId << "UID" << uid;
    });
}

void TaskActions::modify(const QString &title, const QDateTime &end, const QString &what, const ItemCallback &change, bool needTask)
{
    const auto entry = TaskRegistry::find(title, end);
    if (entry.itemId <= 0 || (needTask && entry.kind != TaskRegistry::Task)) {
        Diagnostics::error(what + QStringLiteral(" failed: the entry is not known to the plugin (kind %1).").arg(int(entry.kind)));
        Q_EMIT failed(title, QStringLiteral("unknown entry"));
        return;
    }
    Diagnostics::breadcrumb(what + QStringLiteral(", item %1").arg(entry.itemId));
    withItem(entry.itemId, title, what, [this, title, what, change, needTask](const Akonadi::Item &fetched) {
        const auto original = fetched.hasPayload<KCalendarCore::Incidence::Ptr>() ? fetched.payload<KCalendarCore::Incidence::Ptr>() : KCalendarCore::Incidence::Ptr();
        if (!original || (needTask && original->type() != KCalendarCore::IncidenceBase::TypeTodo)) {
            Diagnostics::error(what + QStringLiteral(" failed: item %1 holds no %2").arg(fetched.id()).arg(needTask ? QStringLiteral("task") : QStringLiteral("incidence")));
            Q_EMIT failed(title, QStringLiteral("wrong item type"));
            return;
        }
        // Work on a copy: the payload is shared with Akonadi's item cache.
        KCalendarCore::Incidence::Ptr copy(original->clone());
        Akonadi::Item item = fetched;
        change(item, copy);
        save(item, copy, title, what);
    });
}

void TaskActions::setCompleted(const QString &title, const QDateTime &end, bool completed)
{
    const QString what = QStringLiteral("Marking task \"%1\" (due %2) as %3").arg(title, end.toString(Qt::ISODate), completed ? QStringLiteral("done") : QStringLiteral("not done"));
    modify(
        title,
        end,
        what,
        [completed](Akonadi::Item &, const KCalendarCore::Incidence::Ptr &incidence) {
            const auto todo = incidence.staticCast<KCalendarCore::Todo>();
            if (completed) {
                // For a recurring task this completes the current occurrence
                // and moves the task on to the next one.
                todo->setCompleted(QDateTime::currentDateTimeUtc());
            } else {
                todo->setCompleted(false);
            }
        },
        true);
}

void TaskActions::moveTask(const QString &title, const QDateTime &end, const QDate &date)
{
    const QString what = QStringLiteral("Moving task \"%1\" (due %2) to %3").arg(title, end.toString(Qt::ISODate), date.toString(Qt::ISODate));
    modify(
        title,
        end,
        what,
        [date](Akonadi::Item &, const KCalendarCore::Incidence::Ptr &incidence) {
            ItemEdits::moveTaskToDate(incidence.staticCast<KCalendarCore::Todo>(), date);
        },
        true);
}

void TaskActions::edit(const QString &title, const QDateTime &end, const QString &newTitle, const QDateTime &newStart, bool allDay, qint64 calendarId)
{
    const QString what = QStringLiteral("Editing \"%1\" (end %2): title \"%3\", start %4, all day %5, calendar %6")
                             .arg(title, end.toString(Qt::ISODate), newTitle, newStart.toString(Qt::ISODate))
                             .arg(allDay)
                             .arg(calendarId);
    const bool recurring = TaskRegistry::find(title, end).recurring;
    modify(title, end, what, [this, newTitle, newStart, allDay, calendarId, recurring, title, what](Akonadi::Item &item, const KCalendarCore::Incidence::Ptr &incidence) {
        if (!newTitle.trimmed().isEmpty()) {
            incidence->setSummary(newTitle.trimmed());
        }
        // Times of a recurring series are changed in Merkuro; the sheet locks them.
        if (!recurring && newStart.isValid()) {
            ItemEdits::moveTo(incidence, newStart, allDay);
        }
        if (calendarId > 0 && calendarId != item.parentCollection().id()) {
            auto move = new Akonadi::ItemMoveJob(item, Akonadi::Collection(calendarId), this);
            connect(move, &KJob::result, this, [this, move, itemId = item.id(), title, what, calendarId](KJob *) {
                if (move->error()) {
                    Diagnostics::error(what + QStringLiteral(" failed: moving item %1 to calendar %2: %3").arg(itemId).arg(calendarId).arg(move->errorString()));
                    Q_EMIT failed(title, move->errorString());
                }
            });
        }
    });
}

void TaskActions::deleteEntry(const QString &title, const QDateTime &end)
{
    const auto entry = TaskRegistry::find(title, end);
    const QString what = QStringLiteral("Deleting \"%1\" (end %2)").arg(title, end.toString(Qt::ISODate));
    if (entry.itemId <= 0) {
        Diagnostics::error(what + QStringLiteral(" failed: the entry is not known to the plugin."));
        Q_EMIT failed(title, QStringLiteral("unknown entry"));
        return;
    }
    withItem(entry.itemId, title, what, [this, title, what](const Akonadi::Item &item) {
        // Keep what is needed to create it again for Undo.
        const auto incidence = item.hasPayload<KCalendarCore::Incidence::Ptr>() ? KCalendarCore::Incidence::Ptr(item.payload<KCalendarCore::Incidence::Ptr>()->clone()) : KCalendarCore::Incidence::Ptr();
        const Akonadi::Collection collection = item.parentCollection();
        const QString mimeType = item.mimeType();
        auto job = new Akonadi::ItemDeleteJob(item, this);
        connect(job, &KJob::result, this, [this, job, itemId = item.id(), incidence, collection, mimeType, title, what](KJob *) {
            if (job->error()) {
                Diagnostics::error(what + QStringLiteral(" failed: item %1: %2").arg(itemId).arg(job->errorString()));
                Q_EMIT failed(title, job->errorString());
                return;
            }
            qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << what << "done, item" << itemId << "UID" << (incidence ? incidence->uid() : QString());
            if (incidence) {
                setUndo(
                    [this, incidence, collection, mimeType, title]() {
                        Akonadi::Item again;
                        again.setMimeType(mimeType);
                        again.setPayload<KCalendarCore::Incidence::Ptr>(incidence);
                        auto create = new Akonadi::ItemCreateJob(again, collection, this);
                        connect(create, &KJob::result, this, [this, create, title, uid = incidence->uid(), collectionId = collection.id()](KJob *) {
                            if (create->error()) {
                                Diagnostics::error(QStringLiteral("Undoing the delete of \"%1\" (UID %2) in calendar %3 failed: %4").arg(title, uid).arg(collectionId).arg(create->errorString()));
                                Q_EMIT failed(title, create->errorString());
                                return;
                            }
                            Q_EMIT undone(title);
                        });
                    },
                    title);
            }
            Q_EMIT deleted(title);
        });
    });
}

void TaskActions::deleteOccurrence(const QString &title, const QDateTime &end, const QDateTime &occurrenceStart)
{
    const QString what = QStringLiteral("Deleting the %1 occurrence of \"%2\"").arg(occurrenceStart.toString(Qt::ISODate), title);
    const auto entry = TaskRegistry::find(title, end);
    modify(title, end, what, [occurrenceStart](Akonadi::Item &, const KCalendarCore::Incidence::Ptr &incidence) {
        ItemEdits::excludeOccurrence(incidence, occurrenceStart);
    });
    if (entry.itemId > 0) {
        setUndo(
            [this, itemId = entry.itemId, title, occurrenceStart]() {
                const QString undoWhat = QStringLiteral("Restoring the %1 occurrence of \"%2\"").arg(occurrenceStart.toString(Qt::ISODate), title);
                withItem(itemId, title, undoWhat, [this, title, occurrenceStart, undoWhat](const Akonadi::Item &item) {
                    KCalendarCore::Incidence::Ptr copy(item.payload<KCalendarCore::Incidence::Ptr>()->clone());
                    ItemEdits::includeOccurrence(copy, occurrenceStart);
                    save(item, copy, title, undoWhat);
                    Q_EMIT undone(title);
                });
            },
            title);
        Q_EMIT deleted(title);
    }
}

void TaskActions::undo()
{
    if (!mUndo) {
        return;
    }
    auto undo = std::move(mUndo);
    mUndo = nullptr;
    Q_EMIT canUndoChanged();
    Diagnostics::breadcrumb(QStringLiteral("undo: %1").arg(mUndoTitle));
    undo();
}

void TaskActions::findCalendar(const QString &title, const QDateTime &end)
{
    const auto entry = TaskRegistry::find(title, end);
    if (entry.itemId <= 0) {
        Q_EMIT calendarFound(title, 0);
        return;
    }
    withItem(entry.itemId, title, QStringLiteral("Looking up the calendar of \"%1\"").arg(title), [this, title](const Akonadi::Item &item) {
        Q_EMIT calendarFound(title, item.parentCollection().id());
    });
}

void TaskActions::openInMerkuro()
{
    if (!QProcess::startDetached(QStringLiteral("merkuro-calendar"), {})) {
        Diagnostics::error(QStringLiteral("Starting merkuro-calendar failed"));
    }
}

#include "moc_taskactions.cpp"
