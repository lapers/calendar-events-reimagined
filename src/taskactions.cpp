/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "taskactions.h"
#include "diagnostics.h"
#include "incidenceflags.h"
#include "itemedits.h"
#include "meetinglinks.h"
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

#include <KCalUtils/IncidenceFormatter>
#include <KCalendarCore/Calendar>
#include <KCalendarCore/FileStorage>
#include <KCalendarCore/MemoryCalendar>
#include <KConfigGroup>
#include <KSharedConfig>

#include <QCoreApplication>
#include <QProcess>
#include <QTimeZone>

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

bool TaskActions::showCard() const
{
    return KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin")).readEntry("showCard", true);
}

QString TaskActions::monthWeeks() const
{
    const KConfigGroup group(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin"));
    return group.readEntry("monthWeeks", QStringLiteral("month")) == QLatin1String("six") ? QStringLiteral("six") : QStringLiteral("month");
}

QString TaskActions::panelPosition() const
{
    const KConfigGroup group(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin"));
    return group.readEntry("panelPosition", QStringLiteral("overlay")) == QLatin1String("left") ? QStringLiteral("left") : QStringLiteral("overlay");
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

namespace
{
QString partStat(KCalendarCore::Attendee::PartStat status)
{
    switch (status) {
    case KCalendarCore::Attendee::Accepted:
        return QStringLiteral("accepted");
    case KCalendarCore::Attendee::Tentative:
        return QStringLiteral("tentative");
    case KCalendarCore::Attendee::Declined:
        return QStringLiteral("declined");
    case KCalendarCore::Attendee::Delegated:
        return QStringLiteral("delegated");
    default:
        return QStringLiteral("none");
    }
}
}

namespace
{
// Everything the clock shows about an entry (see TaskActions::detailsReady).
QVariantMap buildDetails(const KCalendarCore::Incidence::Ptr &incidence, qint64 calendarId)
{
    QVariantMap d;
    d[QStringLiteral("title")] = IncidenceFlags::titleWithoutCancelledPrefix(incidence->summary());
    d[QStringLiteral("description")] = incidence->description();
    d[QStringLiteral("location")] = incidence->location();
    d[QStringLiteral("recurring")] = incidence->recurs();
    d[QStringLiteral("repeat")] = incidence->recurs() ? KCalUtils::IncidenceFormatter::recurrenceString(incidence) : QString();
    d[QStringLiteral("cancelled")] = IncidenceFlags::isCancelled(incidence);
    d[QStringLiteral("url")] = incidence->url().toString();
    const bool todo = incidence->type() == KCalendarCore::IncidenceBase::TypeTodo;
    d[QStringLiteral("kind")] = todo ? int(TaskRegistry::Task) : int(TaskRegistry::Event);
    d[QStringLiteral("priority")] = todo ? incidence->priority() : 0;
    d[QStringLiteral("completed")] = todo && incidence.staticCast<KCalendarCore::Todo>()->isCompleted();

    d[QStringLiteral("calendarId")] = calendarId;
    const QVariantList calendars = qApp ? qApp->property(TaskRegistry::calendarsPropertyName()).toList() : QVariantList();
    for (const QVariant &v : calendars) {
        const QVariantMap cal = v.toMap();
        if (cal.value(QStringLiteral("id")).toLongLong() == calendarId) {
            d[QStringLiteral("calendarName")] = cal.value(QStringLiteral("name"));
            d[QStringLiteral("calendarColor")] = cal.value(QStringLiteral("color"));
        }
    }

    const auto organizer = incidence->organizer();
    d[QStringLiteral("organizer")] = organizer.name().isEmpty() ? organizer.email() : organizer.name();
    QVariantList attendees;
    const auto list = incidence->attendees();
    for (const auto &a : list) {
        attendees << QVariantMap{
            {QStringLiteral("name"), a.name().isEmpty() ? a.email() : a.name()},
            {QStringLiteral("email"), a.email()},
            {QStringLiteral("status"), partStat(a.status())},
        };
    }
    d[QStringLiteral("attendees")] = attendees;
    d[QStringLiteral("reminders")] = KCalUtils::IncidenceFormatter::reminderStringList(incidence);
    QVariantList minutes;
    const auto reminderMinutes = ItemEdits::reminderMinutes(incidence);
    for (const int m : reminderMinutes) {
        minutes << m;
    }
    d[QStringLiteral("reminderMinutes")] = minutes;

    const auto link = MeetingLinks::find({incidence->location(),
                                          incidence->nonKDECustomProperty("X-GOOGLE-CONFERENCE"),
                                          incidence->nonKDECustomProperty("X-MICROSOFT-SKYPETEAMSMEETINGURL"),
                                          incidence->url().toString(),
                                          incidence->description()});
    d[QStringLiteral("joinUrl")] = link.url;
    d[QStringLiteral("joinService")] = link.service;
    return d;
}

// Demo mode (PIMEVENTS_REIMAGINED_DEMO): details come from the demo file,
// as there is no Akonadi item behind an entry.
KCalendarCore::Incidence::Ptr demoIncidence(const QString &title)
{
    static KCalendarCore::MemoryCalendar::Ptr calendar;
    const QString path = qEnvironmentVariable("PIMEVENTS_REIMAGINED_DEMO");
    if (path.isEmpty()) {
        return {};
    }
    if (!calendar) {
        calendar.reset(new KCalendarCore::MemoryCalendar(QTimeZone::systemTimeZone()));
        KCalendarCore::FileStorage(calendar, path).load();
    }
    const auto incidences = calendar->incidences();
    for (const auto &incidence : incidences) {
        if (IncidenceFlags::titleWithoutCancelledPrefix(incidence->summary()) == title && !incidence->hasRecurrenceId()) {
            return incidence;
        }
    }
    return {};
}
}

void TaskActions::requestDetails(const QString &title, const QDateTime &end)
{
    const auto entry = TaskRegistry::find(title, end);
    const double endMs = double(end.toMSecsSinceEpoch());
    if (const auto demo = demoIncidence(title)) {
        QVariantMap d = buildDetails(demo, 0);
        d[QStringLiteral("calendarName")] = demo->nonKDECustomProperty("X-DEMO-CALENDAR");
        d[QStringLiteral("calendarColor")] = demo->nonKDECustomProperty("X-DEMO-COLOR");
        Q_EMIT detailsReady(title, endMs, d);
        return;
    }
    if (entry.itemId <= 0) {
        Q_EMIT detailsReady(title, endMs, {});
        return;
    }
    withItem(entry.itemId, title, QStringLiteral("Reading details of \"%1\"").arg(title), [this, title, endMs](const Akonadi::Item &item) {
        const auto incidence = item.hasPayload<KCalendarCore::Incidence::Ptr>() ? item.payload<KCalendarCore::Incidence::Ptr>() : KCalendarCore::Incidence::Ptr();
        if (!incidence) {
            Q_EMIT detailsReady(title, endMs, {});
            return;
        }
        Q_EMIT detailsReady(title, endMs, buildDetails(incidence, item.parentCollection().id()));
    });
}

void TaskActions::updateField(const QString &title, const QDateTime &end, const QDateTime &occurrenceStart, const QString &field, const QVariant &value, const QString &scope)
{
    const auto entry = TaskRegistry::find(title, end);
    const QString what = QStringLiteral("Changing %1 of \"%2\" (%3)").arg(field, title, scope);
    if (entry.itemId <= 0) {
        Diagnostics::error(what + QStringLiteral(" failed: the entry is not known to the plugin."));
        Q_EMIT failed(title, QStringLiteral("unknown entry"));
        return;
    }
    Diagnostics::breadcrumb(what + QStringLiteral(", item %1").arg(entry.itemId));
    withItem(entry.itemId, title, what, [this, title, what, field, value, scope, occurrenceStart](const Akonadi::Item &fetched) {
        const auto original = fetched.hasPayload<KCalendarCore::Incidence::Ptr>() ? fetched.payload<KCalendarCore::Incidence::Ptr>() : KCalendarCore::Incidence::Ptr();
        if (!original) {
            Diagnostics::error(what + QStringLiteral(" failed: item %1 holds no incidence").arg(fetched.id()));
            Q_EMIT failed(title, QStringLiteral("wrong item type"));
            return;
        }

        if (scope == QLatin1String("occurrence") && original->recurs() && occurrenceStart.isValid()) {
            // Only this occurrence: a new exception item next to the series.
            const QDateTime recurrenceId = original->allDay() ? QDateTime(occurrenceStart.toLocalTime().date(), QTime(0, 0), original->dtStart().timeZone())
                                                              : occurrenceStart.toTimeZone(original->dtStart().timeZone());
            KCalendarCore::Incidence::Ptr exception = KCalendarCore::Calendar::createException(original, recurrenceId);
            if (!exception || !ItemEdits::applyField(exception, field, value)) {
                Diagnostics::error(what + QStringLiteral(" failed: no exception for %1 or bad value").arg(recurrenceId.toString(Qt::ISODate)));
                Q_EMIT failed(title, QStringLiteral("cannot change this occurrence"));
                return;
            }
            Akonadi::Item item;
            item.setMimeType(fetched.mimeType());
            item.setPayload<KCalendarCore::Incidence::Ptr>(exception);
            auto create = new Akonadi::ItemCreateJob(item, fetched.parentCollection(), this);
            connect(create, &KJob::result, this, [this, create, title, what, field](KJob *) {
                if (create->error()) {
                    Diagnostics::error(what + QStringLiteral(" failed: creating the exception: %1").arg(create->errorString()));
                    Q_EMIT failed(title, create->errorString());
                    return;
                }
                const qint64 createdId = create->item().id();
                qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << what << "done, exception item" << createdId;
                setUndo(
                    [this, createdId, title]() {
                        auto job = new Akonadi::ItemDeleteJob(Akonadi::Item(createdId), this);
                        connect(job, &KJob::result, this, [this, job, title, createdId](KJob *) {
                            if (job->error()) {
                                Diagnostics::error(QStringLiteral("Undo: deleting exception item %1 failed: %2").arg(createdId).arg(job->errorString()));
                                Q_EMIT failed(title, job->errorString());
                                return;
                            }
                            Q_EMIT undone(title);
                        });
                    },
                    title);
                Q_EMIT saved(title, field);
            });
            return;
        }

        // The whole entry (or a non-recurring one).
        const KCalendarCore::Incidence::Ptr before(original->clone());
        KCalendarCore::Incidence::Ptr copy(original->clone());
        if (!ItemEdits::applyField(copy, field, value)) {
            Diagnostics::error(what + QStringLiteral(" failed: value %1 does not fit").arg(value.toString()));
            Q_EMIT failed(title, QStringLiteral("value does not fit"));
            return;
        }
        Akonadi::Item item = fetched;
        item.setPayload<KCalendarCore::Incidence::Ptr>(copy);
        auto job = new Akonadi::ItemModifyJob(item, this);
        connect(job, &KJob::result, this, [this, job, title, what, field, before, itemId = item.id()](KJob *) {
            if (job->error()) {
                Diagnostics::error(what + QStringLiteral(" failed: saving item %1 (UID %2): %3").arg(itemId).arg(before->uid(), job->errorString()));
                Q_EMIT failed(title, job->errorString());
                return;
            }
            qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << what << "done, item" << itemId << "UID" << before->uid();
            setUndo(
                [this, itemId, before, title]() {
                    withItem(itemId, title, QStringLiteral("Undoing a change of \"%1\"").arg(title), [this, before, title](const Akonadi::Item &current) {
                        save(current, KCalendarCore::Incidence::Ptr(before->clone()), title, QStringLiteral("Undoing a change of \"%1\"").arg(title));
                        Q_EMIT undone(title);
                    });
                },
                title);
            Q_EMIT saved(title, field);
        });
    });
}

void TaskActions::moveToCalendar(const QString &title, const QDateTime &end, qint64 calendarId)
{
    const auto entry = TaskRegistry::find(title, end);
    const QString what = QStringLiteral("Moving \"%1\" to calendar %2").arg(title).arg(calendarId);
    if (entry.itemId <= 0 || calendarId <= 0) {
        Q_EMIT failed(title, QStringLiteral("unknown entry"));
        return;
    }
    withItem(entry.itemId, title, what, [this, title, what, calendarId](const Akonadi::Item &item) {
        const qint64 fromId = item.parentCollection().id();
        if (fromId == calendarId) {
            return;
        }
        auto move = new Akonadi::ItemMoveJob(item, Akonadi::Collection(calendarId), this);
        connect(move, &KJob::result, this, [this, move, title, what, itemId = item.id(), fromId](KJob *) {
            if (move->error()) {
                Diagnostics::error(what + QStringLiteral(" failed: item %1: %2").arg(itemId).arg(move->errorString()));
                Q_EMIT failed(title, move->errorString());
                return;
            }
            setUndo(
                [this, itemId, fromId, title]() {
                    auto back = new Akonadi::ItemMoveJob(Akonadi::Item(itemId), Akonadi::Collection(fromId), this);
                    connect(back, &KJob::result, this, [this, title](KJob *) {
                        Q_EMIT undone(title);
                    });
                },
                title);
            Q_EMIT saved(title, QStringLiteral("calendar"));
        });
    });
}

#include "moc_taskactions.cpp"
