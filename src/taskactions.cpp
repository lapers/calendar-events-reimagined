/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "taskactions.h"
#include "dateformats.h"
#include "diagnostics.h"
#include "incidenceflags.h"
#include "itemedits.h"
#include "entrytext.h"
#include "meetinglinks.h"
#include "pimeventsplugin_debug.h"
#include "quickadd.h"
#include "settingschangenotifier.h"
#include "taskregistry.h"

#include <KCalendarCore/Event>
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

#include <memory>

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

QString TaskActions::monthTextSize(const QString &value)
{
    if (value == QLatin1String("small") || value == QLatin1String("large")) {
        return value;
    }
    return QStringLiteral("normal");
}

QString TaskActions::monthText() const
{
    return monthTextSize(KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin")).readEntry("monthText", QStringLiteral("normal")));
}

QString TaskActions::dateFormat() const
{
    return KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin")).readEntry("dateFormat", QString());
}

QString TaskActions::shortDateFormat(bool otherYear) const
{
    return DateFormats::shortFormat(dateFormat(), QLocale(), otherYear);
}

QString TaskActions::longDateFormat(bool abbreviated, bool otherYear) const
{
    return DateFormats::longFormat(dateFormat(), QLocale(), abbreviated, otherYear);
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

void TaskActions::save(Akonadi::Item item, const KCalendarCore::Incidence::Ptr &incidence, const QString &title, const QString &what, const std::function<void()> &onSaved)
{
    item.setPayload<KCalendarCore::Incidence::Ptr>(incidence);
    auto job = new Akonadi::ItemModifyJob(item, this);
    connect(job, &KJob::result, this, [this, job, itemId = item.id(), uid = incidence->uid(), title, what, onSaved](KJob *) {
        if (job->error()) {
            Diagnostics::error(what + QStringLiteral(" failed: saving item %1 (UID %2): %3").arg(itemId).arg(uid, job->errorString()));
            Q_EMIT failed(title, job->errorString());
            return;
        }
        qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << what << "done, item" << itemId << "UID" << uid;
        if (onSaved) {
            onSaved();
        }
    });
}

void TaskActions::modify(const QString &title, const QDateTime &end, const QString &what, const ItemCallback &change, bool needTask, const std::function<void(UndoFn)> &onSaved)
{
    const auto entry = TaskRegistry::find(title, end);
    if (entry.itemId <= 0 || (needTask && entry.kind != TaskRegistry::Task)) {
        Diagnostics::error(what + QStringLiteral(" failed: the entry is not known to the plugin (kind %1).").arg(int(entry.kind)));
        Q_EMIT failed(title, QStringLiteral("unknown entry"));
        return;
    }
    Diagnostics::breadcrumb(what + QStringLiteral(", item %1").arg(entry.itemId));
    withItem(entry.itemId, title, what, [this, title, what, change, needTask, onSaved](const Akonadi::Item &fetched) {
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
        if (!onSaved) {
            save(item, copy, title, what);
            return;
        }
        // Undo puts the incidence back as it was before this change.
        const KCalendarCore::Incidence::Ptr before(original->clone());
        save(item, copy, title, what, [this, onSaved, before, itemId = item.id(), title, what]() {
            onSaved([this, before, itemId, title, what]() {
                const QString undoWhat = QStringLiteral("Undoing: ") + what;
                withItem(itemId, title, undoWhat, [this, before, title, undoWhat](const Akonadi::Item &current) {
                    save(current, KCalendarCore::Incidence::Ptr(before->clone()), title, undoWhat, [this, title]() {
                        Q_EMIT undone(title);
                    });
                });
            });
        });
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
        true,
        [this, title, completed](UndoFn undo) {
            setUndo(std::move(undo), title);
            Q_EMIT taskChanged(title, completed ? QStringLiteral("done") : QStringLiteral("notDone"), QDate());
        });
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
        true,
        [this, title, date](UndoFn undo) {
            setUndo(std::move(undo), title);
            Q_EMIT taskChanged(title, QStringLiteral("moved"), date);
        });
}

void TaskActions::moveTasks(const QStringList &titles, const QVariantList &ends, const QDate &date)
{
    if (titles.size() != ends.size() || titles.isEmpty()) {
        return;
    }
    Diagnostics::breadcrumb(QStringLiteral("Moving %1 tasks to %2").arg(titles.size()).arg(date.toString(Qt::ISODate)));
    // Undo functions of the moves that were stored; one Undo runs them all
    // once every move has answered (stored or failed).
    struct Batch {
        QList<UndoFn> undos;
        int waiting = 0;
    };
    auto batch = std::make_shared<Batch>();
    batch->waiting = titles.size();
    const QString label = titles.size() == 1 ? titles.constFirst() : QString::number(titles.size());
    auto finishOne = [this, batch, label, date]() {
        if (--batch->waiting > 0 || batch->undos.isEmpty()) {
            return;
        }
        setUndo(
            [undos = batch->undos]() {
                for (const auto &undo : undos) {
                    undo();
                }
            },
            label);
        Q_EMIT taskChanged(label, batch->undos.size() == 1 ? QStringLiteral("moved") : QStringLiteral("movedMany"), date);
    };
    // A failed move answers through failed(); count it as done for the batch.
    auto failedConnection = std::make_shared<QMetaObject::Connection>();
    *failedConnection = connect(this, &TaskActions::failed, this, [batch, finishOne, failedConnection, titles](const QString &title, const QString &) {
        if (titles.contains(title)) {
            finishOne();
        }
        if (batch->waiting <= 0) {
            QObject::disconnect(*failedConnection);
        }
    });
    for (int i = 0; i < titles.size(); ++i) {
        const QString title = titles.at(i);
        const QDateTime end = ends.at(i).toDateTime();
        const QString what = QStringLiteral("Moving task \"%1\" (due %2) to %3").arg(title, end.toString(Qt::ISODate), date.toString(Qt::ISODate));
        modify(
            title,
            end,
            what,
            [date](Akonadi::Item &, const KCalendarCore::Incidence::Ptr &incidence) {
                ItemEdits::moveTaskToDate(incidence.staticCast<KCalendarCore::Todo>(), date);
            },
            true,
            [batch, finishOne, failedConnection](UndoFn undo) {
                batch->undos << std::move(undo);
                finishOne();
                if (batch->waiting <= 0) {
                    QObject::disconnect(*failedConnection);
                }
            });
    }
}

QVariantMap TaskActions::parseQuickAdd(const QString &text, const QDate &day) const
{
    const auto parsed = QuickAdd::parse(text, day);
    const QDateTime start(parsed.date, parsed.time.isValid() ? parsed.time : QTime(0, 0));
    return {
        {QStringLiteral("title"), parsed.title},
        {QStringLiteral("date"), QDateTime(parsed.date, QTime(0, 0))},
        {QStringLiteral("hasTime"), parsed.time.isValid()},
        {QStringLiteral("start"), start},
    };
}

int TaskActions::chosenCalendarCount() const
{
    const KConfigGroup group(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin"));
    return group.readEntry(QStringLiteral("calendars"), QList<qint64>()).size();
}

qint64 TaskActions::lastCalendar(int kind) const
{
    const KConfigGroup group(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin"));
    const qint64 id = group.readEntry(kind == TaskRegistry::Task ? "lastTaskCalendar" : "lastEventCalendar", qint64(0));
    // Only a calendar that still takes this kind of entry.
    for (const QVariant &v : calendars(kind)) {
        if (v.toMap().value(QStringLiteral("id")).toLongLong() == id) {
            return id;
        }
    }
    const QVariantList available = calendars(kind);
    return available.isEmpty() ? 0 : available.constFirst().toMap().value(QStringLiteral("id")).toLongLong();
}

void TaskActions::create(int kind, const QString &title, const QDateTime &start, bool hasTime, qint64 calendarId)
{
    const bool isTask = kind == TaskRegistry::Task;
    const QString what = QStringLiteral("Creating %1 \"%2\" at %3 (time %4) in calendar %5")
                             .arg(isTask ? QStringLiteral("task") : QStringLiteral("event"), title, start.toString(Qt::ISODate))
                             .arg(hasTime)
                             .arg(calendarId);
    Diagnostics::breadcrumb(what);
    if (title.trimmed().isEmpty() || calendarId <= 0 || !start.isValid()) {
        Diagnostics::error(what + QStringLiteral(" failed: %1").arg(title.trimmed().isEmpty() ? QStringLiteral("no title") : calendarId <= 0 ? QStringLiteral("no calendar") : QStringLiteral("no date")));
        Q_EMIT failed(title, calendarId <= 0 ? QStringLiteral("no calendar takes this kind of entry") : QStringLiteral("nothing to save"));
        return;
    }
    const QDateTime local(start.date(), hasTime ? start.time() : QTime(0, 0), QTimeZone::LocalTime);
    KCalendarCore::Incidence::Ptr incidence;
    QString mimeType;
    if (isTask) {
        KCalendarCore::Todo::Ptr todo(new KCalendarCore::Todo);
        todo->setDtDue(local, true);
        todo->setAllDay(!hasTime);
        incidence = todo;
        mimeType = KCalendarCore::Todo::todoMimeType();
    } else {
        KCalendarCore::Event::Ptr event(new KCalendarCore::Event);
        event->setDtStart(local);
        event->setDtEnd(hasTime ? local.addSecs(3600) : local);
        event->setAllDay(!hasTime);
        incidence = event;
        mimeType = KCalendarCore::Event::eventMimeType();
    }
    incidence->setSummary(title.trimmed());

    Akonadi::Item item;
    item.setMimeType(mimeType);
    item.setPayload<KCalendarCore::Incidence::Ptr>(incidence);
    auto job = new Akonadi::ItemCreateJob(item, Akonadi::Collection(calendarId), this);
    connect(job, &KJob::result, this, [this, job, kind, title = title.trimmed(), local, hasTime, calendarId, what, uid = incidence->uid()](KJob *) {
        if (job->error()) {
            Diagnostics::error(what + QStringLiteral(" failed: %1").arg(job->errorString()));
            Q_EMIT failed(title, job->errorString());
            return;
        }
        const Akonadi::Item createdItem = job->item();
        qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << what << "done, item" << createdItem.id() << "UID" << uid;
        KConfigGroup group(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin"));
        group.writeEntry(kind == TaskRegistry::Task ? "lastTaskCalendar" : "lastEventCalendar", calendarId);
        group.sync();
        setUndo(
            [this, createdItem, title]() {
                auto remove = new Akonadi::ItemDeleteJob(createdItem, this);
                connect(remove, &KJob::result, this, [this, remove, title, itemId = createdItem.id()](KJob *) {
                    if (remove->error()) {
                        Diagnostics::error(QStringLiteral("Undoing the creation of \"%1\" (item %2) failed: %3").arg(title).arg(itemId).arg(remove->errorString()));
                        Q_EMIT failed(title, remove->errorString());
                        return;
                    }
                    Q_EMIT undone(title);
                });
            },
            title);
        Q_EMIT created(title, local, hasTime);
    });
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
    d[QStringLiteral("organizerEmail")] = organizer.email();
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

    const EntryText::Text text = EntryText::fromIncidence(incidence);
    d[QStringLiteral("joinUrl")] = text.joinUrl;
    d[QStringLiteral("joinService")] = text.joinService;
    d[QStringLiteral("phoneUrl")] = text.phoneUrl;
    d[QStringLiteral("titleHtml")] = text.titleHtml;
    d[QStringLiteral("locationHtml")] = text.locationHtml;
    d[QStringLiteral("descriptionHtml")] = text.descriptionHtml;
    d[QStringLiteral("descriptionEdit")] = text.descriptionEdit;
    d[QStringLiteral("descriptionIsJoinLink")] = text.descriptionIsJoinLink;
    d[QStringLiteral("linkHtml")] = text.linkHtml;
    d[QStringLiteral("attachments")] = text.attachments;
    qCDebug(PIMEVENTSPLUGIN_LOG) << "Details of" << incidence->uid() << "in calendar" << calendarId << "join" << (text.joinService.isEmpty() ? QStringLiteral("none") : text.joinService)
                                 << "rich description" << incidence->descriptionIsRich() << "attachments" << text.attachments.size();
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
