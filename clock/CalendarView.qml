/*
    SPDX-FileCopyrightText: 2013 Sebastian Kügler <sebas@kde.org>
    SPDX-FileCopyrightText: 2015 Martin Klapetek <mklapetek@kde.org>
    SPDX-FileCopyrightText: 2021 Carl Schwan <carlschwan@kde.org>
    SPDX-FileCopyrightText: 2023 ivan tkachenko <me@ratijas.tk>
    SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Calendar Events Reimagined: the clock popup as one
// month with the titles of events and tasks in the day cells, and a day
// panel over the right-hand columns that shows the selected day as a list
// (with overdue tasks) or as a timeline. Right-click on any entry for
// Edit…, done/not done, moving tasks, Open in Merkuro and Delete (with
// Undo). Colours come from the Plasma theme; entry colours from the
// calendars. Replaces plasma-workspace's CalendarView.qml in a user copy of
// the digital clock (see clock/ in the calendar-events-reimagined repository).

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2

import org.kde.plasma.plasmoid
import org.kde.plasma.workspace.calendar as PlasmaCalendar
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras
import org.kde.plasma.private.digitalclock
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.dateandtime as DateAndTime

PlasmaExtras.Representation {
    id: calendar

    readonly property var appletInterface: root

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    Layout.minimumWidth: Kirigami.Units.gridUnit * 45
    Layout.preferredWidth: Kirigami.Units.gridUnit * 61
    Layout.maximumWidth: Kirigami.Units.gridUnit * 80
    Layout.minimumHeight: Kirigami.Units.gridUnit * 25
    Layout.preferredHeight: Kirigami.Units.gridUnit * 40
    Layout.maximumHeight: Kirigami.Units.gridUnit * 40

    collapseMarginsHint: true
    // Keeps the popup's own margins; the heading below brings its own header.
    header: Item {}

    // ---------------------------------------------------------------- state

    // The clock's tooltip reads monthView.todayAuxilliaryText of the stock view.
    readonly property QtObject monthView: QtObject {
        readonly property string todayAuxilliaryText: ""
    }

    readonly property date today: root.currentDateTimeInSelectedTimeZone
    property date selectedDate: today
    property bool panelOpen: false
    // The day-list entry that is unfolded for details and editing (entry key).
    property string expandedKey: ""
    property string dayView: "list"
    // Bumped whenever the clock's event data changes, to re-read the cells.
    property int eventsRevision: 0
    Timer {
        id: refreshTimer
        interval: 30
        onTriggered: calendar.eventsRevision++
    }
    // Per-revision results of eventsOf() and kindOf(); a plain JS object, so
    // filling it notifies nothing.
    readonly property var cache: ({ revision: -1, days: {}, kinds: {} })
    // Checkbox states while they are being saved: entry key -> bool.
    property var pendingDone: ({})

    readonly property QtObject taskActions: {
        try {
            return Qt.createQmlObject("import org.kde.plasma.PimCalendarsReimagined\nTaskActions {}", calendar, "taskActions");
        } catch (e) {
            console.warn("Calendar Events Reimagined: task actions unavailable, entries are read-only:", e);
            return null;
        }
    }

    readonly property color cellColor: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.05)
    readonly property color todayColor: Kirigami.ColorUtils.tintWithAlpha(cellColor, Kirigami.Theme.highlightColor, 0.22)
    // Accent text on today's tinted cell, lifted to 4.5:1.
    readonly property color todayAccent: readable(Kirigami.Theme.highlightColor, todayColor)
    // Column of today in the month grid (-1 when another month is shown).
    readonly property int todayColumn: {
        const shown = calendarBackend.month === today.getMonth() + 1 && calendarBackend.year === today.getFullYear();
        return shown ? (today.getDay() - calendarBackend.firstDayOfWeek + 7) % 7 : -1;
    }
    readonly property real lineHeight: Math.round(Kirigami.Theme.smallFont.pixelSize * 1.35)
    // Task lines are taller so their checkbox is a target of its own.
    readonly property real taskLineHeight: Math.round(lineHeight * 1.35)
    readonly property bool muteRecurring: taskActions ? taskActions.muteRecurring : false
    readonly property bool showNext: taskActions ? taskActions.showNext : false
    readonly property bool showCard: taskActions ? taskActions.showCard : true
    readonly property bool leftPanel: taskActions ? taskActions.panelPosition === "left" : false
    readonly property bool sixWeeks: taskActions ? taskActions.monthWeeks === "six" : false
    readonly property bool dayPanelShown: leftPanel || panelOpen

    // Demo/screenshot hook (PIMEVENTS_REIMAGINED_DEMO_STATE): open the popup
    // by itself and show the given state. Does nothing in normal use.
    Timer {
        id: demoTimer
        interval: 2500
        running: calendar.taskActions !== null && calendar.taskActions.demoState !== ""
        onTriggered: {
            if (!root.expanded) {
                root.expanded = true;
                restart();
                return;
            }
            const parts = calendar.taskActions.demoState.split(":");
            const view = parts[0];
            if (parts.length > 1) {
                const d = parts[1].split("-").map(Number);
                calendar.selectDay(new Date(d[0], d[1] - 1, d[2]));
                calendar.dayView = view === "timeline" ? "timeline" : "list";
            }
            if ((view === "card" || view === "edit") && parts.length > 2) {
                const entry = calendar.eventsOf(calendar.selectedDate).find(ev => ev.title === parts.slice(2).join(":"));
                if (entry && view === "edit") {
                    calendar.editEntry(entry, calendar.selectedDate);
                } else if (entry) {
                    calendar.panelOpen = false;
                    for (let i = 0; i < dayRepeater.count; ++i) {
                        const cell = dayRepeater.itemAt(i);
                        if (cell && calendar.sameDay(cell.day, calendar.selectedDate)) {
                            eventCard.openFor(entry, calendar.selectedDate, cell);
                            calendar.demoCardShown = true;
                        }
                    }
                }
            }
            if (view === "menu" && parts.length > 2) {
                const entry = calendar.eventsOf(calendar.selectedDate).find(ev => ev.title === parts.slice(2).join(":"));
                if (entry) {
                    entryMenu.entry = entry;
                    entryMenu.day = calendar.selectedDate;
                    entryMenu.popup(dayPanel, Kirigami.Units.gridUnit * 2, Kirigami.Units.gridUnit * 8);
                }
            }
            console.info("Calendar Events Reimagined: demo state", calendar.taskActions.demoState);
            if (calendar.taskActions.demoShot !== "") {
                demoShotTimer.start();
            }
        }
    }
    Timer {
        id: demoShotTimer
        interval: 2000
        onTriggered: {
            // The popup's content (menus live in the window's overlay and are not included).
            calendar.grabToImage(result => {
                const saved = result.saveToFile(calendar.taskActions.demoShot);
                console.info("Calendar Events Reimagined: demo screenshot", calendar.taskActions.demoShot, saved ? "saved" : "FAILED");
            });
        }
    }

    // Screenshots grab only this item; paint the background the popup frame gives.
    Rectangle {
        z: -100
        anchors.fill: parent
        visible: calendar.taskActions !== null && calendar.taskActions.demoShot !== ""
        color: Kirigami.Theme.backgroundColor
    }

    Component.onCompleted: console.info("Calendar Events Reimagined: month popup loaded (based on plasma-workspace @BASE_VERSION@), task actions", taskActions !== null ? "available" : "missing",
        taskActions ? "| panel " + taskActions.panelPosition + ", weeks " + taskActions.monthWeeks + ", day view " + taskActions.defaultDayView : "")

    Connections {
        target: root

        function onExpandedChanged() {
            if (root.expanded) {
                calendar.goToToday();
                calendar.forceActiveFocus();
            }
        }
    }

    // ------------------------------------------------------------ keyboard

    // Arrow keys move the selected day, Enter opens it, Escape closes the
    // day panel, Ctrl+Z undoes the last delete.
    focus: true
    Keys.onPressed: event => {
        const steps = { [Qt.Key_Left]: -1, [Qt.Key_Right]: 1, [Qt.Key_Up]: -7, [Qt.Key_Down]: 7 };
        if (eventCard.opened) {
            return;
        }
        if (steps[event.key] !== undefined) {
            const next = addDays(selectedDate, steps[event.key]);
            if (next.getMonth() + 1 !== calendarBackend.month || next.getFullYear() !== calendarBackend.year) {
                calendarBackend.goToYearAndMonth(next.getFullYear(), next.getMonth() + 1);
            }
            selectDay(next);
            event.accepted = true;
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            panelOpen = true;
            event.accepted = true;
        } else if (event.key === Qt.Key_Escape && panelOpen) {
            panelOpen = false;
            event.accepted = true;
        }
    }
    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: calendar.taskActions !== null && calendar.taskActions.canUndo
        onActivated: {
            calendar.taskActions.undo();
            messageBar.hide();
        }
    }

    // ------------------------------------------------------------- helpers

    // On open: the whole month, today selected, the day panel closed until
    // a day is clicked (owner's choice).
    function goToToday() {
        // Reloading the month costs a full round of the event plugins; skip
        // it when the current month is already shown.
        if (calendarBackend.month !== today.getMonth() + 1 || calendarBackend.year !== today.getFullYear()) {
            calendarBackend.resetToToday();
        }
        selectedDate = today;
        panelOpen = false;
        expandedKey = "";
        dayView = taskActions ? taskActions.defaultDayView : "list";
    }

    function startOfDay(d) {
        return new Date(d.getFullYear(), d.getMonth(), d.getDate());
    }

    function sameDay(a, b) {
        return a.getFullYear() === b.getFullYear() && a.getMonth() === b.getMonth() && a.getDate() === b.getDate();
    }

    function addDays(d, n) {
        return new Date(d.getFullYear(), d.getMonth(), d.getDate() + n);
    }

    function isoWeek(d) {
        const t = new Date(Date.UTC(d.getFullYear(), d.getMonth(), d.getDate()));
        const day = t.getUTCDay() || 7;
        t.setUTCDate(t.getUTCDate() + 4 - day);
        const yearStart = new Date(Date.UTC(t.getUTCFullYear(), 0, 1));
        return Math.ceil(((t - yearStart) / 86400000 + 1) / 7);
    }

    function entryKey(ev) {
        return ev.title + "\u001f" + ev.endDateTime.getTime();
    }

    function freshCache() {
        if (cache.revision !== eventsRevision) {
            cache.revision = eventsRevision;
            cache.days = {};
            cache.kinds = {};
        }
        return cache;
    }

    // 0: other plugin (holidays), 1: event, 2: task.
    function kindOf(ev) {
        if (!taskActions) {
            return 0;
        }
        const c = freshCache();
        const key = entryKey(ev);
        let kind = c.kinds[key];
        if (kind === undefined) {
            kind = taskActions.kind(ev.title, ev.endDateTime);
            c.kinds[key] = kind;
        }
        return kind;
    }

    function isDone(ev) {
        const pending = pendingDone[entryKey(ev)];
        return pending !== undefined ? pending : ev.isMinor;
    }

    // Cancelled meeting or completed task (minor holidays keep their look).
    function isDimmed(ev) {
        return kindOf(ev) !== 0 && isDone(ev);
    }

    function isOverdueOn(ev, day) {
        return kindOf(ev) === 2 && ev.endDateTime - startOfDay(day) < 0;
    }

    function eventsOf(day) {
        eventsRevision; // dependency
        const c = freshCache();
        const dayKey = day.getFullYear() * 10000 + day.getMonth() * 100 + day.getDate();
        if (c.days[dayKey] !== undefined) {
            return c.days[dayKey];
        }
        const list = Array.from(calendarBackend.daysModel.eventsForDate(day));
        list.sort((a, b) => {
            if (a.isAllDay !== b.isAllDay) {
                return a.isAllDay ? -1 : 1;
            }
            return a.startDateTime - b.startDateTime;
        });
        c.days[dayKey] = list;
        return list;
    }

    // Entries of a day cell: overdue tasks are folded into one line on today.
    function cellEntries(day) {
        const all = eventsOf(day);
        const current = all.filter(ev => !isOverdueOn(ev, day));
        // Cancelled meetings and done tasks go to the bottom of the cell.
        const ordered = current.filter(ev => !isDimmed(ev)).concat(current.filter(ev => isDimmed(ev)));
        const overdue = all.length - current.length;
        return overdue > 0 ? [{ overdueCount: overdue }].concat(ordered) : ordered;
    }

    function luminance(c) {
        const ch = v => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4);
        return 0.2126 * ch(c.r) + 0.7152 * ch(c.g) + 0.0722 * ch(c.b);
    }

    function contrast(a, b) {
        const la = luminance(a), lb = luminance(b);
        return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05);
    }

    // The calendar colour as text, lifted towards the text colour until it
    // reads on the cell (4.5:1).
    function readable(c, background) {
        let out = c;
        for (let t = 0.1; contrast(out, background) < 4.5 && t <= 1.0; t += 0.1) {
            out = Kirigami.ColorUtils.tintWithAlpha(c, Kirigami.Theme.textColor, t);
        }
        return out;
    }

    function textOnFill(c) {
        return contrast(Qt.color("#141414"), c) >= contrast(Qt.color("#ffffff"), c) ? "#141414" : "#ffffff";
    }

    // Time in the user's locale without seconds ("9:30 AM", "09:30").
    function shortTime(d) {
        return d.toLocaleTimeString(Qt.locale(), Locale.ShortFormat);
    }

    function formatShortDate(d) {
        const format = Qt.locale().dateFormat(Locale.ShortFormat).replace(/[./ ]*Y{2,4}[./ ]*/i, '');
        return Qt.formatDate(d, format);
    }

    function toggleDone(ev, done) {
        const pending = Object.assign({}, pendingDone);
        pending[entryKey(ev)] = done;
        pendingDone = pending;
        taskActions.setCompleted(ev.title, ev.endDateTime, done);
    }

    // How many entries fit into @p available pixels; the last line is kept
    // for "+N" when not all of them fit.
    function fitCount(entries, available) {
        const heightOf = ev => ev.overdueCount === undefined && kindOf(ev) === 2 ? taskLineHeight : lineHeight;
        let total = 0;
        for (const ev of entries) {
            total += heightOf(ev);
        }
        if (total <= available) {
            return entries.length;
        }
        // Not all fit: keep one line for "+N", but always show one entry.
        let used = lineHeight;
        let n = 0;
        while (n < entries.length && used + heightOf(entries[n]) <= available) {
            used += heightOf(entries[n]);
            n++;
        }
        return Math.max(1, n);
    }

    // "Next: Team sync in 35 min · 2 tasks open" for today's panel.
    function nextSummary() {
        const now = today;
        const events = eventsOf(now);
        const timed = events.filter(ev => kindOf(ev) === 1 && !ev.isAllDay && !isDimmed(ev));
        const running = timed.find(ev => ev.startDateTime <= now && ev.endDateTime > now);
        const upcoming = timed.filter(ev => ev.startDateTime > now).sort((a, b) => a.startDateTime - b.startDateTime)[0];
        const openTasks = events.filter(ev => kindOf(ev) === 2 && !isDone(ev)).length;
        let text;
        if (upcoming) {
            const minutes = Math.round((upcoming.startDateTime - now) / 60000);
            text = minutes <= 90
                ? i18nc("@info next meeting", "Next: %1 in %2 min", upcoming.title, minutes)
                : i18nc("@info next meeting", "Next: %1 at %2", upcoming.title, calendar.shortTime(upcoming.startDateTime));
        } else if (running) {
            text = i18nc("@info meeting in progress", "Now: %1 until %2", running.title, calendar.shortTime(running.endDateTime));
        } else {
            text = i18nc("@info", "No more meetings today");
        }
        if (openTasks > 0) {
            text += " · " + i18ncp("@info", "%1 task open", "%1 tasks open", openTasks);
        }
        return text;
    }

    // ---- details and editing (EventCard, EntryDetails)

    // Plain text with its links made clickable; long links are shortened.
    function linkify(text) {
        const escaped = String(text).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
        const linked = escaped.replace(/https?:\/\/[^\s<>"']+/g, url => {
            const shown = url.replace(/^https?:\/\//, "");
            return '<a href="' + url + '">' + (shown.length > 40 ? shown.slice(0, 38) + "…" : shown) + "</a>";
        });
        return linked.replace(/\n/g, "<br>");
    }

    // "Tuesday, 15 December · 12:00 PM – 1:00 PM", "… · All day", "Due …".
    function whenText(ev, onDay) {
        const date = (kindOf(ev) === 2 ? ev.endDateTime : ev.startDateTime).toLocaleDateString(Qt.locale(), "dddd, d MMMM");
        if (kindOf(ev) === 2) {
            return ev.isAllDay ? i18nc("@info task due date", "Due %1", date) : i18nc("@info task due date and time", "Due %1 · %2", date, shortTime(ev.endDateTime));
        }
        if (ev.isAllDay) {
            return i18nc("@info", "%1 · All day", date);
        }
        return date + " · " + shortTime(ev.startDateTime) + " – " + shortTime(ev.endDateTime);
    }

    // When the entry starts, for the Join button: urgent in the last 5 minutes.
    function startsIn(ev) {
        const now = today;
        const minutes = Math.round((ev.startDateTime - now) / 60000);
        if (ev.endDateTime <= now) {
            return { text: i18nc("@info", "ended"), urgent: false };
        }
        if (ev.startDateTime <= now) {
            return { text: i18nc("@info", "now"), urgent: true };
        }
        if (minutes < 60) {
            return { text: i18ncp("@info", "starts in %1 min", "starts in %1 min", minutes), urgent: minutes <= 5 };
        }
        if (sameDay(ev.startDateTime, now)) {
            return { text: i18nc("@info", "at %1", shortTime(ev.startDateTime)), urgent: false };
        }
        const days = Math.round((startOfDay(ev.startDateTime) - startOfDay(now)) / 86400000);
        return { text: i18ncp("@info", "in %1 day", "in %1 days", days), urgent: false };
    }

    function answerColor(status) {
        return status === "accepted" ? Kirigami.Theme.positiveTextColor
             : status === "tentative" ? Kirigami.Theme.neutralTextColor
             : status === "declined" ? Kirigami.Theme.negativeTextColor
             : Kirigami.Theme.disabledTextColor;
    }

    function answerText(status) {
        return status === "accepted" ? i18nc("@info attendee answer", "accepted")
             : status === "tentative" ? i18nc("@info attendee answer", "maybe")
             : status === "declined" ? i18nc("@info attendee answer", "declined")
             : i18nc("@info attendee answer", "no answer");
    }

    function reminderText(minutes) {
        if (minutes === 0) {
            return i18nc("@info reminder", "At start");
        }
        if (minutes % 1440 === 0) {
            return i18ncp("@info reminder", "%1 day before", "%1 days before", minutes / 1440);
        }
        if (minutes % 60 === 0) {
            return i18ncp("@info reminder", "%1 hour before", "%1 hours before", minutes / 60);
        }
        return i18ncp("@info reminder", "%1 minute before", "%1 minutes before", minutes);
    }

    // Opens the day panel on the entry's day with the entry unfolded.
    function editEntry(ev, onDay) {
        selectedDate = onDay;
        dayView = "list";
        panelOpen = true;
        expandedKey = entryKey(ev);
    }

    // Saves a field; keeps the entry unfolded under its new title or time.
    function saveField(ev, field, value, scope) {
        if (field === "title") {
            expandedKey = value + "\u001f" + ev.endDateTime.getTime();
        } else if (field === "times") {
            const end = kindOf(ev) === 2 ? value.start : (value.allDay ? value.start : value.end);
            expandedKey = ev.title + "\u001f" + new Date(end).getTime();
        }
        taskActions.updateField(ev.title, ev.endDateTime, ev.startDateTime, field, value, scope);
    }

    function selectDay(day) {
        selectedDate = day;
        panelOpen = true;
    }

    // ------------------------------------------------------------ backends

    PlasmaCalendar.EventPluginsManager {
        id: eventPluginsManager
        enabledPlugins: Plasmoid.configuration.enabledCalendarPlugins
    }

    PlasmaCalendar.Calendar {
        id: calendarBackend

        days: 7
        weeks: 6
        firstDayOfWeek: Plasmoid.configuration.firstDayOfWeek > -1 ? Plasmoid.configuration.firstDayOfWeek : Qt.locale().firstDayOfWeek
        today: calendar.today

        Component.onCompleted: daysModel.setPluginsManager(eventPluginsManager)
    }

    Connections {
        target: calendarBackend.daysModel

        // Events arrive in many small batches while a month loads; redraw
        // the cells once per burst instead of once per batch.
        function onAgendaUpdated(updatedDate: date) {
            refreshTimer.restart();
        }
        function onModelReset() {
            refreshTimer.restart();
        }
        function onDataChanged() {
            refreshTimer.restart();
        }
    }

    Connections {
        target: calendar.taskActions

        function onFailed(title: string, message: string) {
            // Show the stored state again and say so once.
            const pending = {};
            for (const key in calendar.pendingDone) {
                if (!key.startsWith(title + "\u001f")) {
                    pending[key] = calendar.pendingDone[key];
                }
            }
            calendar.pendingDone = pending;
            messageBar.show(i18nc("@info", "Could not save “%1”: %2", title, message), false);
        }
        function onDeleted(title: string) {
            messageBar.show(i18nc("@info", "Deleted “%1”", title), true);
        }
        function onUndone(title: string) {
            messageBar.hide();
        }
        function onSaved(title: string, field: string) {
            messageBar.show(i18nc("@info", "Saved “%1”", title), true);
        }
    }

    // ------------------------------------------------------------- heading

    PlasmaExtras.PlasmoidHeading {
        id: heading

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
        }

        contentItem: RowLayout {
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Heading {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.largeSpacing
                level: 1
                text: calendarBackend.monthName + " " + calendarBackend.year
                textFormat: Text.PlainText
                elide: Text.ElideRight
            }

            PlasmaComponents.ToolButton {
                visible: ApplicationIntegration.calendarInstalled
                text: i18nc("@action:button Add event", "Add…")
                icon.name: "list-add"
                onClicked: ApplicationIntegration.launchCalendar()
            }
            PlasmaComponents.ToolButton {
                icon.name: Qt.application.layoutDirection === Qt.RightToLeft ? "go-next" : "go-previous"
                display: QQC2.AbstractButton.IconOnly
                text: i18nc("@action:button", "Previous month")
                onClicked: calendarBackend.previousMonth()
                PlasmaComponents.ToolTip.text: text
                PlasmaComponents.ToolTip.visible: hovered
            }
            PlasmaComponents.ToolButton {
                text: i18nc("@action:button", "Today")
                onClicked: {
                    calendarBackend.resetToToday();
                    calendar.selectedDate = calendar.today;
                }
            }
            PlasmaComponents.ToolButton {
                icon.name: Qt.application.layoutDirection === Qt.RightToLeft ? "go-previous" : "go-next"
                display: QQC2.AbstractButton.IconOnly
                text: i18nc("@action:button", "Next month")
                onClicked: calendarBackend.nextMonth()
                PlasmaComponents.ToolTip.text: text
                PlasmaComponents.ToolTip.visible: hovered
            }
            PlasmaComponents.ToolButton {
                visible: Plasmoid.internalAction("configure").enabled
                icon.name: "configure"
                display: QQC2.AbstractButton.IconOnly
                text: Plasmoid.internalAction("configure").text
                onClicked: Plasmoid.internalAction("configure").trigger()
                PlasmaComponents.ToolTip.text: text
                PlasmaComponents.ToolTip.visible: hovered
            }
            PlasmaComponents.ToolButton {
                checkable: true
                checked: Plasmoid.configuration.pin
                icon.name: "window-pin"
                display: QQC2.AbstractButton.IconOnly
                text: i18n("Keep Open")
                onToggled: Plasmoid.configuration.pin = checked
                PlasmaComponents.ToolTip.text: text
                PlasmaComponents.ToolTip.visible: hovered
            }
        }
    }

    // --------------------------------------------------------- month grid

    Item {
        id: monthArea

        anchors {
            top: heading.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }

        Row {
            id: weekdayBar

            // Left panel: the month starts right of it.
            x: calendar.leftPanel ? dayPanel.width + 1 : 0
            width: parent.width - x
            height: Kirigami.Units.gridUnit * 1.4

            Repeater {
                model: 7

                PlasmaComponents.Label {
                    required property int index

                    width: weekdayBar.width / 7
                    height: weekdayBar.height
                    leftPadding: Kirigami.Units.smallSpacing
                    verticalAlignment: Text.AlignVCenter
                    text: Qt.locale().dayName((calendarBackend.firstDayOfWeek + index) % 7, Locale.ShortFormat).toUpperCase()
                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                    font.weight: index === calendar.todayColumn ? Font.Bold : Font.Normal
                    color: index === calendar.todayColumn ? calendar.readable(Kirigami.Theme.highlightColor, Kirigami.Theme.backgroundColor) : Kirigami.Theme.textColor
                    opacity: index === calendar.todayColumn ? 1 : 0.7
                    textFormat: Text.PlainText
                }
            }
        }

        Rectangle {
            id: gridBackground

            anchors {
                top: weekdayBar.bottom
                left: parent.left
                leftMargin: calendar.leftPanel ? dayPanel.width + 1 : 0
                right: parent.right
                bottom: parent.bottom
            }
            color: Kirigami.Theme.backgroundColor

            Grid {
                id: monthGrid

                anchors.fill: parent
                columns: 7
                spacing: 1

                // Plasma's model always holds 6 weeks, starting with a whole week of
                // the previous month when the 1st is the first day of the week.
                // Show only the weeks this month uses (4 to 6), so cells are taller,
                // unless the "Always 6" setting asks for the stock grid.
                readonly property int leadingDays: {
                    const first = new Date(calendarBackend.year, calendarBackend.month - 1, 1);
                    const dow = first.getDay() === 0 ? 7 : first.getDay();
                    const fdw = calendarBackend.firstDayOfWeek === 0 ? 7 : calendarBackend.firstDayOfWeek;
                    return fdw < dow ? dow - fdw : 7 - (fdw - dow);
                }
                readonly property int skippedCells: !calendar.sixWeeks && leadingDays === 7 ? 7 : 0
                readonly property int weekRows: calendar.sixWeeks ? 6 : Math.ceil((leadingDays - skippedCells + new Date(calendarBackend.year, calendarBackend.month, 0).getDate()) / 7)

                readonly property real cellWidth: (width - 6 * spacing) / 7
                readonly property real cellHeight: (height - (weekRows - 1) * spacing) / weekRows

                Repeater {
                    id: dayRepeater
                    model: calendarBackend.daysModel

                    delegate: Rectangle {
                        id: cell

                        required property int index
                        required property var model

                        readonly property date day: new Date(model.yearNumber, model.monthNumber - 1, model.dayNumber)
                        readonly property bool inMonth: model.monthNumber === calendarBackend.month
                        readonly property bool isToday: calendar.sameDay(day, calendar.today)
                        readonly property bool isSelected: calendar.dayPanelShown && calendar.sameDay(day, calendar.selectedDate)
                        readonly property var entries: {
                            model.eventCount; // dependency on the model's change signals
                            model.eventColor;
                            return calendar.cellEntries(day);
                        }
                        readonly property int shownCount: calendar.fitCount(entries, height - dayNumber.height - 2)

                        visible: index >= monthGrid.skippedCells && index < monthGrid.skippedCells + monthGrid.weekRows * 7
                        width: monthGrid.cellWidth
                        height: monthGrid.cellHeight
                        color: isToday ? calendar.todayColor : calendar.cellColor
                        Accessible.role: Accessible.Button
                        Accessible.name: day.toLocaleDateString(Qt.locale(), Locale.LongFormat) + (isToday ? ", " + i18nc("@info:accessible", "today") : "")
                            + ", " + i18ncp("@info:accessible", "%1 entry", "%1 entries", entries.length)
                        clip: true

                        Rectangle {
                            anchors.fill: parent
                            color: "transparent"
                            border.width: 2
                            border.color: Kirigami.Theme.highlightColor
                            visible: cell.isSelected
                            z: 2
                        }

                        TapHandler {
                            onTapped: calendar.selectDay(cell.day)
                        }

                        Column {
                            anchors.fill: parent
                            spacing: 0
                            // Days of the neighbouring months recede, entries included.
                            opacity: cell.inMonth ? 1 : 0.55

                            readonly property date lineDay: cell.day
                            readonly property color lineBackground: cell.color
                            readonly property real lineWidth: cell.width

                            Row {
                                id: dayNumber

                                leftPadding: Kirigami.Units.smallSpacing
                                spacing: Kirigami.Units.smallSpacing

                                PlasmaComponents.Label {
                                    id: dayNumberLabel
                                    text: cell.model.dayNumber
                                    font.pixelSize: Kirigami.Theme.defaultFont.pixelSize * 1.35
                                    font.bold: cell.isToday
                                    color: cell.isToday ? calendar.todayAccent : Kirigami.Theme.textColor
                                    textFormat: Text.PlainText
                                }
                                // Today: the whole cell is tinted, the number and "Today" in the accent colour.
                                PlasmaComponents.Label {
                                    visible: cell.isToday
                                    anchors.baseline: dayNumberLabel.baseline
                                    text: i18nc("@label in today's cell", "Today")
                                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                                    font.weight: Font.DemiBold
                                    color: calendar.todayAccent
                                    textFormat: Text.PlainText
                                }
                                PlasmaComponents.Label {
                                    visible: cell.index % 7 === 0 && Plasmoid.configuration.showWeekNumbers
                                    text: calendar.isoWeek(cell.day)
                                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize * 0.9
                                    opacity: 0.55
                                    textFormat: Text.PlainText
                                }
                            }

                            Repeater {
                                model: cell.entries.slice(0, cell.shownCount)

                                delegate: entryLineComponent
                            }

                            PlasmaComponents.Label {
                                visible: cell.entries.length > cell.shownCount
                                leftPadding: Kirigami.Units.smallSpacing
                                text: "+" + (cell.entries.length - cell.shownCount)
                                font: Kirigami.Theme.smallFont
                                opacity: 0.7
                                textFormat: Text.PlainText
                            }
                        }
                    }
                }
            }
        }

        // ------------------------------------------------------- day panel

        Rectangle {
            id: dayPanel

            // Over the month on the right (opened by a click on a day), or a
            // column left of the month that is always there (setting).
            visible: calendar.dayPanelShown
            anchors {
                top: parent.top
                right: calendar.leftPanel ? undefined : parent.right
                left: calendar.leftPanel ? parent.left : undefined
                bottom: parent.bottom
            }
            width: calendar.leftPanel ? Kirigami.Units.gridUnit * 17 : Math.max(Kirigami.Units.gridUnit * 17, monthGrid.cellWidth * 2 + 1)
            color: Kirigami.Theme.backgroundColor
            z: 5

            Kirigami.Separator {
                anchors {
                    top: parent.top
                    bottom: parent.bottom
                    right: calendar.leftPanel ? undefined : parent.left
                    left: calendar.leftPanel ? parent.right : undefined
                }
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Kirigami.Heading {
                    Layout.fillWidth: true
                    Layout.margins: Kirigami.Units.largeSpacing
                    Layout.bottomMargin: Kirigami.Units.smallSpacing
                    level: 3
                    text: calendar.selectedDate.toLocaleDateString(Qt.locale(), Locale.LongFormat)
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }

                // Setting "Show the next meeting and open tasks" (off by default).
                PlasmaComponents.Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: Kirigami.Units.largeSpacing
                    Layout.rightMargin: Kirigami.Units.largeSpacing
                    Layout.bottomMargin: Kirigami.Units.smallSpacing
                    visible: calendar.showNext && calendar.sameDay(calendar.selectedDate, calendar.today)
                    text: {
                        calendar.eventsRevision;
                        return calendar.nextSummary();
                    }
                    font.weight: Font.DemiBold
                    color: calendar.readable(Kirigami.Theme.highlightColor, Kirigami.Theme.backgroundColor)
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: Kirigami.Units.largeSpacing
                    Layout.rightMargin: Kirigami.Units.smallSpacing
                    Layout.bottomMargin: Kirigami.Units.smallSpacing

                    // List / Timeline as one segmented control.
                    QQC2.ButtonGroup {
                        id: viewGroup
                    }
                    Row {
                        Layout.fillWidth: true
                        spacing: 0

                        PlasmaComponents.Button {
                            text: i18nc("@option:radio day panel view", "List")
                            checkable: true
                            checked: calendar.dayView !== "timeline"
                            QQC2.ButtonGroup.group: viewGroup
                            onClicked: calendar.dayView = "list"
                        }
                        PlasmaComponents.Button {
                            text: i18nc("@option:radio day panel view", "Timeline")
                            checkable: true
                            checked: calendar.dayView === "timeline"
                            QQC2.ButtonGroup.group: viewGroup
                            onClicked: calendar.dayView = "timeline"
                        }
                    }
                    PlasmaComponents.ToolButton {
                        visible: !calendar.leftPanel
                        icon.name: "window-close"
                        display: QQC2.AbstractButton.IconOnly
                        text: i18nc("@action:button", "Close day")
                        onClicked: calendar.panelOpen = false
                        PlasmaComponents.ToolTip.text: text
                        PlasmaComponents.ToolTip.visible: hovered
                    }
                }

                Kirigami.Separator {
                    Layout.fillWidth: true
                }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: calendar.dayView === "timeline" ? 1 : 0

                    // ------------------------------------------------------ day: list view

                    QQC2.ScrollView {
                        id: dayList

                        readonly property var entries: {
                            const all = calendar.eventsOf(calendar.selectedDate);
                            const current = all.filter(ev => !calendar.isOverdueOn(ev, calendar.selectedDate));
                            const overdue = all.filter(ev => calendar.isOverdueOn(ev, calendar.selectedDate));
                            return { list: current.concat(overdue), firstOverdue: overdue.length > 0 ? current.length : -1 };
                        }

                        ListView {
                            id: listView
                            model: dayList.entries.list
                            clip: true
                            activeFocusOnTab: true
                            keyNavigationEnabled: true

                            delegate: PlasmaComponents.ItemDelegate {
                                id: row

                                required property var modelData
                                required property int index

                                readonly property int kind: calendar.kindOf(modelData)
                                readonly property bool isTask: kind === 2
                                readonly property bool done: calendar.isDone(modelData)
                                readonly property bool dimmed: calendar.isDimmed(modelData)
                                readonly property bool overdue: calendar.isOverdueOn(modelData, calendar.selectedDate)
                                readonly property bool hasTime: !modelData.isAllDay
                                readonly property bool expanded: calendar.expandedKey === calendar.entryKey(modelData)

                                // A click anywhere on the entry's line (not in its unfolded
                                // details, not on the checkbox) unfolds or folds it.
                                onClicked: {
                                    if (kind === 0) {
                                        return;
                                    }
                                    const p = summaryGrid.mapFromItem(row, pressX, pressY);
                                    if (p.y <= summaryGrid.height + Kirigami.Units.smallSpacing) {
                                        calendar.expandedKey = expanded ? "" : calendar.entryKey(modelData);
                                    }
                                }

                                width: ListView.view.width
                                hoverEnabled: true
                                Accessible.description: modelData.description

                                TapHandler {
                                    acceptedButtons: Qt.RightButton
                                    onTapped: entryMenu.openFor(row.modelData, calendar.selectedDate)
                                }
                                TapHandler {
                                    acceptedButtons: Qt.LeftButton
                                    onLongPressed: entryMenu.openFor(row.modelData, calendar.selectedDate)
                                }
                                Keys.onMenuPressed: entryMenu.openFor(row.modelData, calendar.selectedDate)
                                Keys.onPressed: event => {
                                    if (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier)) {
                                        entryMenu.openFor(row.modelData, calendar.selectedDate);
                                        event.accepted = true;
                                    }
                                }
                                Accessible.name: (row.hasTime ? calendar.shortTime(row.modelData.startDateTime) + ", " : "")
                                    + (row.isTask ? i18nc("@info:accessible", "Task") + ": " : "") + row.modelData.title
                                    + (row.overdue ? ", " + i18nc("@info:accessible", "overdue") : "")
                                    + (row.dimmed ? ", " + (row.isTask ? i18nc("@info:accessible", "done") : i18nc("@info:accessible", "cancelled")) : "")

                                PlasmaComponents.ToolTip {
                                    text: row.modelData.description
                                    visible: text !== "" && row.hovered
                                }

                                contentItem: ColumnLayout {
                                    spacing: 0

                                    ColumnLayout {
                                        visible: row.index === dayList.entries.firstOverdue
                                        Layout.fillWidth: true
                                        Layout.bottomMargin: Kirigami.Units.smallSpacing
                                        spacing: Kirigami.Units.smallSpacing

                                        Kirigami.Separator {
                                            Layout.fillWidth: true
                                        }
                                        PlasmaComponents.Label {
                                            text: i18nc("@title:group tasks past their due date", "Overdue")
                                            font: Kirigami.Theme.smallFont
                                            opacity: 0.7
                                            textFormat: Text.PlainText
                                        }
                                    }

                                    GridLayout {
                                        id: summaryGrid
                                        Layout.fillWidth: true
                                        columns: 4

                                        HoverHandler {
                                            enabled: row.kind !== 0
                                            cursorShape: Qt.PointingHandCursor
                                        }
                                        rows: 2
                                        rowSpacing: 0
                                        columnSpacing: Kirigami.Units.largeSpacing
                                        opacity: row.dimmed ? 0.6 : 1

                                        Rectangle {
                                            Layout.row: 0
                                            Layout.column: 0
                                            Layout.rowSpan: 2
                                            Layout.fillHeight: true
                                            width: 4
                                            color: row.modelData.eventColor
                                            visible: row.modelData.eventColor !== ""
                                        }

                                        PlasmaComponents.Label {
                                            Layout.row: 0
                                            Layout.column: 1
                                            Layout.minimumWidth: timeMetrics.width
                                            horizontalAlignment: Qt.AlignRight
                                            visible: row.hasTime || row.overdue
                                            text: row.overdue ? calendar.formatShortDate(row.modelData.endDateTime)
                                                : calendar.sameDay(row.modelData.startDateTime, calendar.selectedDate) ? Qt.formatTime(row.modelData.startDateTime)
                                                : calendar.formatShortDate(row.modelData.startDateTime)
                                            color: row.overdue ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
                                            textFormat: Text.PlainText
                                        }
                                        PlasmaComponents.Label {
                                            Layout.row: 1
                                            Layout.column: 1
                                            Layout.minimumWidth: timeMetrics.width
                                            horizontalAlignment: Qt.AlignRight
                                            visible: row.hasTime || row.overdue
                                            text: row.overdue ? i18nc("@label task past its due date", "overdue")
                                                : row.isTask ? ""
                                                : calendar.sameDay(row.modelData.endDateTime, calendar.selectedDate) ? Qt.formatTime(row.modelData.endDateTime)
                                                : calendar.formatShortDate(row.modelData.endDateTime)
                                            color: row.overdue ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
                                            opacity: row.overdue ? 1 : 0.7
                                            font: row.overdue ? Kirigami.Theme.smallFont : Kirigami.Theme.defaultFont
                                            textFormat: Text.PlainText
                                        }

                                        PlasmaComponents.CheckBox {
                                            Layout.row: 0
                                            Layout.column: 2
                                            Layout.rowSpan: 2
                                            Layout.alignment: Qt.AlignVCenter
                                            visible: row.isTask && calendar.taskActions !== null
                                            checked: row.done
                                            Accessible.name: row.done
                                                ? i18nc("@action:button", "Mark not done: %1", row.modelData.title)
                                                : i18nc("@action:button", "Mark done: %1", row.modelData.title)
                                            onToggled: {
                                                calendar.toggleDone(row.modelData, checked);
                                                checked = Qt.binding(() => row.done);
                                            }
                                        }

                                        PlasmaComponents.Label {
                                            Layout.row: 0
                                            Layout.column: 3
                                            Layout.rowSpan: 2
                                            Layout.fillWidth: true
                                            text: row.modelData.title
                                            font.strikeout: row.dimmed
                                            font.weight: row.expanded ? Font.DemiBold : Font.Normal
                                            textFormat: Text.PlainText
                                            verticalAlignment: Text.AlignVCenter
                                            wrapMode: Text.Wrap
                                            maximumLineCount: 2
                                            elide: Text.ElideRight
                                        }
                                    }

                                    // Unfolded: details, each value editable in place.
                                    Loader {
                                        Layout.fillWidth: true
                                        Layout.topMargin: Kirigami.Units.smallSpacing
                                        Layout.leftMargin: Kirigami.Units.largeSpacing
                                        active: row.expanded
                                        visible: active
                                        // Built in the background so the click is answered at once.
                                        asynchronous: true
                                        sourceComponent: EntryDetails {
                                            view: calendar
                                            entry: row.modelData
                                            day: calendar.selectedDate
                                        }
                                    }
                                }
                            }

                            PlasmaExtras.PlaceholderMessage {
                                anchors.centerIn: parent
                                width: parent.width - Kirigami.Units.gridUnit * 2
                                visible: listView.count === 0
                                iconName: "checkmark"
                                text: calendar.sameDay(calendar.selectedDate, calendar.today) ? i18n("No events for today") : i18n("No events for this day")
                            }
                        }

                        TextMetrics {
                            id: timeMetrics
                            font: Kirigami.Theme.defaultFont
                            text: Qt.formatTime(new Date(2000, 11, 12, 12, 12))
                        }
                    }
                    // -------------------------------------------------- day: timeline view

                    ColumnLayout {
                        id: timeline

                        spacing: 0

                        readonly property real hourHeight: Kirigami.Units.gridUnit * 1.6
                        readonly property var all: calendar.eventsOf(calendar.selectedDate)
                        // All-day entries and tasks sit above the timeline; overdue tasks are left out.
                        readonly property var chips: all.filter(ev => !calendar.isOverdueOn(ev, calendar.selectedDate) && (ev.isAllDay || calendar.kindOf(ev) === 2))
                        readonly property var blocks: {
                            const dayStart = calendar.startOfDay(calendar.selectedDate);
                            // A block is never shorter than one line of text; for laying out
                            // columns it counts as tall as it is drawn, so short meetings
                            // followed closely by others go side by side instead of overlapping.
                            const minHours = (calendar.lineHeight + 6) / hourHeight;
                            const items = all.filter(ev => !ev.isAllDay && calendar.kindOf(ev) !== 2).map(ev => {
                                const s = Math.max(0, (ev.startDateTime - dayStart) / 3600000);
                                const e = Math.min(24, Math.max(s + 0.25, (ev.endDateTime - dayStart) / 3600000));
                                return { ev: ev, start: s, end: e, drawnEnd: Math.max(e, s + minHours), column: 0, columns: 1 };
                            });
                            // Overlapping entries go side by side.
                            const columnEnds = [];
                            for (const it of items) {
                                let c = columnEnds.findIndex(end => end <= it.start);
                                if (c < 0) {
                                    c = columnEnds.length;
                                    columnEnds.push(0);
                                }
                                columnEnds[c] = it.drawnEnd;
                                it.column = c;
                            }
                            for (const it of items) {
                                it.columns = Math.max(...items.filter(o => o.start < it.drawnEnd && o.drawnEnd > it.start).map(o => o.column)) + 1;
                            }
                            return items;
                        }

                        Flow {
                            Layout.fillWidth: true
                            Layout.margins: Kirigami.Units.smallSpacing
                            visible: timeline.chips.length > 0
                            spacing: Kirigami.Units.smallSpacing / 2

                            readonly property date lineDay: calendar.selectedDate
                            readonly property color lineBackground: Kirigami.Theme.backgroundColor
                            readonly property real lineWidth: timeline.width / 2 - Kirigami.Units.smallSpacing

                            Repeater {
                                model: timeline.chips
                                delegate: entryLineComponent
                            }
                        }

                        Flickable {
                            id: timelineFlick

                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            contentHeight: 24 * timeline.hourHeight
                            QQC2.ScrollBar.vertical: QQC2.ScrollBar {}

                            Component.onCompleted: scrollToDay()
                            Connections {
                                target: calendar
                                function onSelectedDateChanged() {
                                    timelineFlick.scrollToDay();
                                }
                            }
                            function scrollToDay() {
                                // Today: an hour before now; another day: half an hour before its first entry.
                                let hour = timeline.blocks.length > 0 ? Math.min(...timeline.blocks.map(b => b.start)) - 0.5 : 8;
                                if (calendar.sameDay(calendar.selectedDate, calendar.today)) {
                                    hour = (calendar.today - calendar.startOfDay(calendar.today)) / 3600000 - 1;
                                }
                                contentY = Math.max(0, Math.min(contentHeight - height, hour * timeline.hourHeight));
                            }

                            Item {
                                id: hoursArea
                                width: timelineFlick.width
                                height: timelineFlick.contentHeight

                                readonly property real labelWidth: hourMetrics.width + Kirigami.Units.largeSpacing

                                TextMetrics {
                                    id: hourMetrics
                                    font: Kirigami.Theme.smallFont
                                    text: Qt.formatTime(new Date(2000, 0, 1, 12, 0), Qt.locale().timeFormat(Locale.ShortFormat))
                                }

                                Repeater {
                                    model: 24

                                    Item {
                                        id: hourRow
                                        required property int index
                                        y: index * timeline.hourHeight
                                        width: hoursArea.width
                                        height: timeline.hourHeight

                                        PlasmaComponents.Label {
                                            width: hoursArea.labelWidth - Kirigami.Units.smallSpacing
                                            horizontalAlignment: Text.AlignRight
                                            y: -height / 2
                                            visible: hourRow.index > 0
                                            text: Qt.formatTime(new Date(2000, 0, 1, hourRow.index, 0), Qt.locale().timeFormat(Locale.ShortFormat))
                                            font: Kirigami.Theme.smallFont
                                            opacity: 0.7
                                        }
                                        Rectangle {
                                            x: hoursArea.labelWidth
                                            width: parent.width - x
                                            height: 1
                                            color: Kirigami.Theme.textColor
                                            opacity: 0.12
                                        }
                                    }
                                }

                                Repeater {
                                    model: timeline.blocks

                                    delegate: Rectangle {
                                        id: block

                                        required property var modelData
                                        readonly property real areaWidth: hoursArea.width - hoursArea.labelWidth - Kirigami.Units.smallSpacing * 2
                                        readonly property bool dimmed: calendar.isDimmed(modelData.ev)

                                        x: hoursArea.labelWidth + Kirigami.Units.smallSpacing + modelData.column * areaWidth / modelData.columns
                                        y: modelData.start * timeline.hourHeight + 1
                                        width: areaWidth / modelData.columns - 2
                                        height: Math.max(calendar.lineHeight + 6, (modelData.end - modelData.start) * timeline.hourHeight - 2)
                                        radius: 2
                                        readonly property color baseColor: modelData.ev.eventColor || Kirigami.Theme.highlightColor
                                        // Cancelled: a washed-out fill and struck text, no transparency on the text.
                                        color: dimmed ? Kirigami.ColorUtils.tintWithAlpha(baseColor, Kirigami.Theme.backgroundColor, 0.6) : baseColor
                                        Accessible.role: Accessible.StaticText
                                        Accessible.name: blockLabel.text + (dimmed ? ", " + i18nc("@info:accessible", "cancelled") : "")
                                        HoverHandler {
                                            id: blockHover
                                        }
                                        PlasmaComponents.ToolTip.text: blockLabel.text
                                        PlasmaComponents.ToolTip.visible: blockHover.hovered && blockLabel.truncated
                                        PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay

                                        PlasmaComponents.Label {
                                            id: blockLabel
                                            anchors.fill: parent
                                            anchors.margins: 3
                                            text: calendar.shortTime(block.modelData.ev.startDateTime) + "–" + calendar.shortTime(block.modelData.ev.endDateTime) + " " + block.modelData.ev.title
                                            color: calendar.textOnFill(block.color)
                                            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                                            font.strikeout: block.dimmed
                                            wrapMode: Text.Wrap
                                            elide: Text.ElideRight
                                            textFormat: Text.PlainText
                                        }

                                        TapHandler {
                                            acceptedButtons: Qt.RightButton
                                            onTapped: entryMenu.openFor(block.modelData.ev, calendar.selectedDate)
                                        }
                                    }
                                }

                                // Now line on today.
                                Rectangle {
                                    visible: calendar.sameDay(calendar.selectedDate, calendar.today)
                                    x: hoursArea.labelWidth
                                    width: hoursArea.width - x
                                    height: 2
                                    y: (calendar.today - calendar.startOfDay(calendar.today)) / 3600000 * timeline.hourHeight
                                    color: Kirigami.Theme.negativeTextColor
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // ---------------------------------------------------- entry line (cell)

    Component {
        id: entryLineComponent

    Item {
        id: line

        required property var modelData
        // Set by the Column or Flow the line is created in.
        readonly property date day: parent ? parent.lineDay : new Date()
        readonly property color background: parent ? parent.lineBackground : Kirigami.Theme.backgroundColor
        width: parent ? parent.lineWidth : 0

        readonly property bool isOverdueFold: modelData.overdueCount !== undefined
        readonly property int kind: isOverdueFold ? 0 : calendar.kindOf(modelData)
        readonly property bool dimmed: !isOverdueFold && calendar.isDimmed(modelData)
        readonly property bool filled: isOverdueFold || (modelData.isAllDay && !dimmed)
        readonly property color fill: isOverdueFold ? Kirigami.Theme.negativeBackgroundColor : modelData.eventColor

        // Recurring meetings recede so one-off entries stand out (setting).
        readonly property bool muted: calendar.muteRecurring && kind === 1 && !dimmed && calendar.taskActions.isRecurring(modelData.title, modelData.endDateTime)

        height: kind === 2 ? calendar.taskLineHeight : calendar.lineHeight
        opacity: muted ? 0.55 : 1

        Rectangle {
            anchors.fill: parent
            anchors.leftMargin: 1
            anchors.rightMargin: 1
            visible: line.filled
            color: line.fill
        }

        HoverHandler {
            id: lineHover
            cursorShape: line.isOverdueFold || line.kind !== 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
        }
        // Hover: the line lights up, so it is clear it opens this entry.
        Rectangle {
            anchors.fill: parent
            anchors.leftMargin: 1
            anchors.rightMargin: 1
            visible: lineHover.hovered && (line.kind !== 0 || line.isOverdueFold)
            color: line.filled ? Qt.rgba(1, 1, 1, 0.22) : Kirigami.ColorUtils.tintWithAlpha(line.background, Kirigami.Theme.highlightColor, 0.35)
            border.width: 1
            border.color: Kirigami.Theme.highlightColor
            radius: 2
        }
        PlasmaComponents.ToolTip.text: line.isOverdueFold ? "" : line.modelData.title + (line.modelData.isAllDay ? ""
            : " · " + calendar.shortTime(line.modelData.startDateTime)
              + (line.kind === 2 ? "" : "–" + calendar.shortTime(line.modelData.endDateTime)))
        PlasmaComponents.ToolTip.visible: lineHover.hovered && label.truncated
        PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
        Accessible.role: Accessible.StaticText
        Accessible.name: line.isOverdueFold ? label.text
            : (line.kind === 2 ? i18nc("@info:accessible", "Task") + ": " : "") + line.modelData.title
              + (line.dimmed ? ", " + (line.kind === 2 ? i18nc("@info:accessible", "done") : i18nc("@info:accessible", "cancelled")) : "")

        Row {
            id: lineRow
            anchors.fill: parent
            anchors.leftMargin: taskBox.visible ? 0 : Kirigami.Units.smallSpacing / 2 + 1
            anchors.rightMargin: 2
            spacing: taskBox.visible ? 0 : Kirigami.Units.smallSpacing / 2
            opacity: line.dimmed ? 0.6 : 1

            // The checkbox: its own click target (the whole line height and
            // a margin on each side), apart from the title, which selects the day.
            Item {
                id: taskBox
                visible: line.kind === 2
                width: line.height
                height: line.height

                Rectangle {
                    anchors.centerIn: parent
                    width: Math.round(line.height * 0.62)
                    height: width
                    radius: 2
                    color: line.dimmed ? label.color
                        : boxArea.containsMouse ? Kirigami.ColorUtils.tintWithAlpha(line.background, Kirigami.Theme.highlightColor, 0.35) : "transparent"
                    border.width: boxArea.containsMouse ? 2 : 1
                    border.color: boxArea.containsMouse ? Kirigami.Theme.highlightColor : label.color

                    Kirigami.Icon {
                        anchors.fill: parent
                        anchors.margins: 1
                        visible: line.dimmed
                        source: "checkmark"
                        color: line.background
                        isMask: true
                    }
                }

                MouseArea {
                    id: boxArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    enabled: calendar.taskActions !== null
                    Accessible.role: Accessible.CheckBox
                    Accessible.checkable: true
                    Accessible.checked: line.dimmed
                    Accessible.name: line.dimmed ? i18nc("@action:button", "Mark not done: %1", line.modelData.title)
                                                 : i18nc("@action:button", "Mark done: %1", line.modelData.title)
                    onClicked: calendar.toggleDone(line.modelData, !line.dimmed)
                }
            }

            PlasmaComponents.Label {
                id: label
                anchors.verticalCenter: parent.verticalCenter
                width: lineRow.width - (taskBox.visible ? taskBox.width + lineRow.spacing : 0)
                text: line.isOverdueFold ? i18ncp("@label in a day cell", "%1 overdue task", "%1 overdue tasks", line.modelData.overdueCount) : line.modelData.title
                textFormat: Text.PlainText
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                font.weight: line.filled ? Font.DemiBold : Font.Normal
                font.strikeout: line.dimmed
                color: line.isOverdueFold ? calendar.readable(Kirigami.Theme.negativeTextColor, line.fill)
                    : line.filled ? calendar.textOnFill(line.fill)
                    : line.dimmed ? Kirigami.Theme.textColor
                    : calendar.readable(line.modelData.eventColor || Kirigami.Theme.textColor, line.background)
                elide: Text.ElideRight
                wrapMode: Text.NoWrap
            }
        }

        TapHandler {
            acceptedButtons: Qt.RightButton
            enabled: !line.isOverdueFold
            onTapped: entryMenu.openFor(line.modelData, line.day)
        }
        TapHandler {
            acceptedButtons: Qt.LeftButton
            // Touch: a long press opens the entry menu.
            onLongPressed: if (!line.isOverdueFold) entryMenu.openFor(line.modelData, line.day)
            onTapped: {
                if (line.isOverdueFold) {
                    calendar.selectDay(line.day);
                    calendar.dayView = "list";
                    return;
                }
                // An entry: its card next to it (setting), else the day
                // panel with the entry unfolded.
                if (calendar.showCard) {
                    calendar.selectedDate = line.day;
                    eventCard.openFor(line.modelData, line.day, line);
                } else {
                    calendar.editEntry(line.modelData, line.day);
                }
            }
        }
    }
    }

    // ---------------------------------------------------------- entry menu

    EventCard {
        id: eventCard
        view: calendar
        parent: calendar
    }

    // Screenshots only: popups are drawn outside this item, so a copy of the
    // card is placed here, where the demo screenshot can see it.
    property bool demoCardShown: false
    Rectangle {
        visible: calendar.demoCardShown && eventCard.opened
        z: 60
        x: eventCard.x
        y: eventCard.y
        width: eventCard.width
        height: demoCardBody.implicitHeight
        color: Kirigami.Theme.backgroundColor
        radius: Kirigami.Units.cornerRadius
        border.color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.25)
        EventCardBody {
            id: demoCardBody
            width: parent.width
            card: eventCard
        }
    }

    component MenuEntry: PlasmaComponents.MenuItem {
        // Hidden items take no space.
        height: visible ? implicitHeight : 0
    }

    PlasmaComponents.Menu {
        id: entryMenu

        property var entry: null
        property date day
        readonly property int kind: entry ? calendar.kindOf(entry) : 0
        readonly property bool isTask: kind === 2
        readonly property bool recurring: entry && calendar.taskActions ? calendar.taskActions.isRecurring(entry.title, entry.endDateTime) : false
        readonly property bool overdue: entry ? calendar.isOverdueOn(entry, day) : false
        readonly property bool done: entry ? calendar.isDone(entry) : false

        function openFor(ev, onDay) {
            if (!calendar.taskActions || calendar.kindOf(ev) === 0) {
                return; // holidays and other plugins: nothing to act on
            }
            entry = ev;
            day = onDay;
            popup();
        }

        MenuEntry {
            text: i18nc("@action:inmenu", "Edit…")
            icon.name: "document-edit"
            onTriggered: calendar.editEntry(entryMenu.entry, entryMenu.day)
        }
        MenuEntry {
            visible: entryMenu.isTask
            text: entryMenu.done ? i18nc("@action:inmenu", "Mark not done") : i18nc("@action:inmenu", "Mark done")
            icon.name: entryMenu.done ? "edit-undo" : "checkmark"
            onTriggered: calendar.toggleDone(entryMenu.entry, !entryMenu.done)
        }
        MenuEntry {
            visible: entryMenu.isTask && !entryMenu.recurring && !entryMenu.overdue
            text: i18nc("@action:inmenu", "Postpone to tomorrow")
            icon.name: "go-next"
            onTriggered: calendar.taskActions.moveTask(entryMenu.entry.title, entryMenu.entry.endDateTime, calendar.addDays(calendar.today, 1))
        }
        MenuEntry {
            visible: entryMenu.isTask && !entryMenu.recurring && entryMenu.overdue
            text: i18nc("@action:inmenu", "Move to today")
            icon.name: "go-jump-today"
            onTriggered: calendar.taskActions.moveTask(entryMenu.entry.title, entryMenu.entry.endDateTime, calendar.startOfDay(calendar.today))
        }
        MenuEntry {
            visible: entryMenu.isTask && !entryMenu.recurring && entryMenu.overdue
            text: i18nc("@action:inmenu", "Move to tomorrow")
            icon.name: "go-next"
            onTriggered: calendar.taskActions.moveTask(entryMenu.entry.title, entryMenu.entry.endDateTime, calendar.addDays(calendar.today, 1))
        }
        MenuEntry {
            visible: entryMenu.isTask && !entryMenu.recurring
            text: i18nc("@action:inmenu", "Move to date…")
            icon.name: "view-calendar-day"
            onTriggered: moveDatePopup.openFor(entryMenu.entry)
        }
        MenuEntry {
            text: i18nc("@action:inmenu", "Open in Merkuro")
            icon.name: "org.kde.merkuro.calendar"
            onTriggered: calendar.taskActions.openInMerkuro()
        }
        PlasmaComponents.MenuSeparator {}
        MenuEntry {
            visible: entryMenu.recurring
            text: i18nc("@action:inmenu", "Delete this occurrence")
            icon.name: "edit-delete"
            onTriggered: calendar.taskActions.deleteOccurrence(entryMenu.entry.title, entryMenu.entry.endDateTime, entryMenu.entry.startDateTime)
        }
        MenuEntry {
            text: entryMenu.recurring ? i18nc("@action:inmenu", "Delete series") : i18nc("@action:inmenu", "Delete")
            icon.name: "edit-delete"
            onTriggered: calendar.taskActions.deleteEntry(entryMenu.entry.title, entryMenu.entry.endDateTime)
        }
    }

    DateAndTime.DatePopup {
        id: moveDatePopup

        property var entry: null
        function openFor(ev) {
            entry = ev;
            value = ev.endDateTime;
            open();
        }
        onAccepted: calendar.taskActions.moveTask(entry.title, entry.endDateTime, calendar.startOfDay(value))
    }

    // ------------------------------------------------- undo / message bar

    Rectangle {
        id: messageBar

        property bool withUndo: false
        property alias text: messageLabel.text

        function show(message, undo) {
            text = message;
            withUndo = undo;
            visible = true;
            hideTimer.restart();
        }
        function hide() {
            visible = false;
        }

        visible: false
        z: 30
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Kirigami.Units.largeSpacing
        }
        width: barRow.implicitWidth + Kirigami.Units.largeSpacing * 2
        height: barRow.implicitHeight + Kirigami.Units.smallSpacing * 2
        radius: Kirigami.Units.cornerRadius
        color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.12)
        border.color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.25)

        HoverHandler {
            id: barHover
        }
        Accessible.role: Accessible.AlertMessage
        Accessible.name: messageLabel.text
        Timer {
            id: hideTimer
            interval: 15000
            onTriggered: barHover.hovered ? restart() : messageBar.hide()
        }

        RowLayout {
            id: barRow
            anchors.centerIn: parent
            spacing: Kirigami.Units.largeSpacing

            PlasmaComponents.Label {
                id: messageLabel
                textFormat: Text.PlainText
            }
            PlasmaComponents.Button {
                visible: messageBar.withUndo && calendar.taskActions !== null && calendar.taskActions.canUndo
                text: i18nc("@action:button", "Undo")
                icon.name: "edit-undo"
                onClicked: {
                    calendar.taskActions.undo();
                    messageBar.hide();
                }
            }
        }
    }
}
