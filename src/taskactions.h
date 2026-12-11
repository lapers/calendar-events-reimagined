/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <Akonadi/Item>

#include <KCalendarCore/Incidence>

#include <QDateTime>
#include <QObject>
#include <QVariantList>

#include <functional>

/**
 * QML helper for the fork's clock popup (org.kde.plasma.PimCalendarsReimagined).
 * Entries are named by "title + end time" because the clock gives QML no UID
 * (see TaskRegistry). Every change goes through Akonadi, which syncs it to the
 * server (Radicale, Google). Failures are logged with item id and UID and
 * reported with failed().
 */
class TaskActions : public QObject
{
    Q_OBJECT
    /// "list" or "timeline": how the day panel opens ([PIMEventsPlugin] dayView).
    Q_PROPERTY(QString defaultDayView READ defaultDayView NOTIFY defaultDayViewChanged)
    /// [PIMEventsPlugin] muteRecurring (default true).
    Q_PROPERTY(bool muteRecurring READ muteRecurring NOTIFY defaultDayViewChanged)
    /// [PIMEventsPlugin] showNext (default false).
    Q_PROPERTY(bool showNext READ showNext NOTIFY defaultDayViewChanged)
    /// [PIMEventsPlugin] showCard (default true).
    Q_PROPERTY(bool showCard READ showCard NOTIFY defaultDayViewChanged)
    /// [PIMEventsPlugin] panelPosition: "overlay" (default) or "left".
    Q_PROPERTY(QString panelPosition READ panelPosition NOTIFY defaultDayViewChanged)
    /// [PIMEventsPlugin] monthWeeks: "month" (default) or "six".
    Q_PROPERTY(QString monthWeeks READ monthWeeks NOTIFY defaultDayViewChanged)
    /// Whether the last delete can still be undone.
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY canUndoChanged)
    /// For screenshots: PIMEVENTS_REIMAGINED_DEMO_STATE, e.g. "month",
    /// "list:2026-12-08", "timeline:2026-12-10" or "menu:2026-12-08:Title".
    /// The popup opens by itself in that state. Empty in normal use.
    Q_PROPERTY(QString demoState READ demoState CONSTANT)
    /// For screenshots: PIMEVENTS_REIMAGINED_DEMO_SHOT, a PNG path the popup
    /// saves itself to once the demo state is shown.
    Q_PROPERTY(QString demoShot READ demoShot CONSTANT)

public:
    explicit TaskActions(QObject *parent = nullptr);

    /// 0: not from this plugin (holidays, other plugins), 1: event, 2: task.
    Q_INVOKABLE int kind(const QString &title, const QDateTime &end) const;
    /// Whether the entry belongs to a recurring series.
    Q_INVOKABLE bool isRecurring(const QString &title, const QDateTime &end) const;
    /// Calendars that can take this kind of entry (1 event, 2 task): id, name, color.
    Q_INVOKABLE QVariantList calendars(int kind) const;
    /// Calendar (collection id) the entry is in, 0 if unknown; answered by calendarFound().
    Q_INVOKABLE void findCalendar(const QString &title, const QDateTime &end);

    Q_INVOKABLE void setCompleted(const QString &title, const QDateTime &end, bool completed);
    Q_INVOKABLE void moveTask(const QString &title, const QDateTime &end, const QDate &date);
    Q_INVOKABLE void edit(const QString &title, const QDateTime &end, const QString &newTitle, const QDateTime &newStart, bool allDay, qint64 calendarId);
    Q_INVOKABLE void deleteEntry(const QString &title, const QDateTime &end);
    Q_INVOKABLE void deleteOccurrence(const QString &title, const QDateTime &end, const QDateTime &occurrenceStart);
    Q_INVOKABLE void undo();

    /// Fetches everything the clock shows about an entry; answered by detailsReady().
    Q_INVOKABLE void requestDetails(const QString &title, const QDateTime &end);
    /// Saves one field edited in place (see ItemEdits::applyField). For a
    /// recurring entry, @p scope "occurrence" changes only the occurrence
    /// starting at @p occurrenceStart (an exception is created), "all" the
    /// series. Answered by saved() or failed(); Undo restores the old state.
    Q_INVOKABLE void updateField(const QString &title, const QDateTime &end, const QDateTime &occurrenceStart, const QString &field, const QVariant &value, const QString &scope);
    /// Moves an entry to another calendar.
    Q_INVOKABLE void moveToCalendar(const QString &title, const QDateTime &end, qint64 calendarId);
    Q_INVOKABLE void openInMerkuro();

    [[nodiscard]] QString defaultDayView() const;
    [[nodiscard]] bool muteRecurring() const;
    [[nodiscard]] bool showNext() const;
    [[nodiscard]] bool showCard() const;
    [[nodiscard]] QString panelPosition() const;
    [[nodiscard]] QString monthWeeks() const;
    [[nodiscard]] bool canUndo() const;
    [[nodiscard]] QString demoState() const;
    [[nodiscard]] QString demoShot() const;

Q_SIGNALS:
    void failed(const QString &title, const QString &message);
    void deleted(const QString &title);
    void undone(const QString &title);
    void calendarFound(const QString &title, qint64 calendarId);
    /// Details of an entry: title, description, location, repeat, recurring,
    /// calendarId, calendarName, calendarColor, organizer, attendees (name,
    /// email, status), reminders (text), reminderMinutes, joinUrl,
    /// joinService, url, kind, priority, completed.
    void detailsReady(const QString &title, double endMs, const QVariantMap &details);
    void saved(const QString &title, const QString &field);
    void defaultDayViewChanged();
    void canUndoChanged();

private:
    using ItemCallback = std::function<void(Akonadi::Item &item, const KCalendarCore::Incidence::Ptr &incidence)>;
    /// Fetches the entry's item and runs @p change on a copy of its incidence; then saves it.
    void modify(const QString &title, const QDateTime &end, const QString &what, const ItemCallback &change, bool needTask = false);
    void withItem(qint64 itemId, const QString &title, const QString &what, const std::function<void(const Akonadi::Item &)> &use);
    void save(Akonadi::Item item, const KCalendarCore::Incidence::Ptr &incidence, const QString &title, const QString &what);
    void setUndo(std::function<void()> undo, const QString &title);

    std::function<void()> mUndo;
    QString mUndoTitle;
};
