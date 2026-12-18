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
    // The last change sent, run again by Retry when it failed.
    property var lastAction: null
    // Set by "Edit…": the unfolded entry starts with its title in edit mode
    // and its row is highlighted for a moment.
    property bool editRequested: false
    // The entry whose row is scrolled to and lit up once ("Edit…").
    property string revealKey: ""
    // Title of an entry just made with quick add: its row scrolls into view
    // and lights up once it arrives (cleared after a few seconds).
    property string newTitle: ""
    Timer {
        id: newTitleTimer
        interval: 5000
        onTriggered: calendar.newTitle = ""
    }
    Connections {
        target: calendar.taskActions
        function onCreated(title: string, start: var, hasTime: bool) {
            calendar.newTitle = title;
            newTitleTimer.restart();
        }
    }

    readonly property QtObject taskActions: {
        try {
            return Qt.createQmlObject("import org.kde.plasma.PimCalendarsReimagined\nTaskActions {}", calendar, "taskActions");
        } catch (e) {
            console.warn("Calendar Events Reimagined: task actions unavailable, entries are read-only:", e);
            return null;
        }
    }

    // Calendar accounts that stopped syncing (see AccountWatch); null with the stock plugin.
    readonly property QtObject accountWatch: {
        try {
            return Qt.createQmlObject("import org.kde.plasma.PimCalendarsReimagined\nAccountWatch {}", calendar, "accountWatch");
        } catch (e) {
            console.warn("Calendar Events Reimagined: account watch unavailable:", e);
            return null;
        }
    }

    // The day was chosen with the arrow keys: its cell is outlined even while
    // the day panel is closed (else the choice was invisible until Enter).
    property bool keyboardSelecting: false

    readonly property color cellColor: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.05)
    // Days of the neighbouring months: the surface recedes, the text stays readable.
    // Dark themes: the plain background (darker than the month's cells). Light
    // themes: the plain background is the brightest surface and looked like the
    // active month, so a grey a step darker than the month's cells.
    readonly property bool lightTheme: luminance(Kirigami.Theme.backgroundColor) > 0.5
    readonly property color otherMonthColor: lightTheme
        ? Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.11)
        : Kirigami.Theme.backgroundColor
    // Secondary text (end times, week numbers, weekday names): dimmer, still 4.5:1.
    readonly property color mutedTextColor: dimmedReadable(Kirigami.Theme.textColor, cellColor)
    readonly property color todayColor: Kirigami.ColorUtils.tintWithAlpha(cellColor, Kirigami.Theme.highlightColor, 0.22)
    // Accent text on today's tinted cell, lifted to 4.5:1.
    readonly property color todayAccent: readable(Kirigami.Theme.highlightColor, todayColor)
    // Column of today in the month grid (-1 when another month is shown).
    readonly property int todayColumn: {
        const shown = calendarBackend.month === today.getMonth() + 1 && calendarBackend.year === today.getFullYear();
        return shown ? (today.getDay() - calendarBackend.firstDayOfWeek + 7) % 7 : -1;
    }
    // Text in the month's cells (setting "Text in the month"): the theme's
    // small font, one pixel less, or two more.
    readonly property string monthText: taskActions ? taskActions.monthText : "normal"
    readonly property real monthFontSize: Kirigami.Theme.smallFont.pixelSize + (monthText === "small" ? -1 : monthText === "large" ? 2 : 0)
    readonly property real lineHeight: Math.round(monthFontSize * 1.35)
    // Cells wide enough show the start time before a meeting's title (round six).
    readonly property bool cellTimes: monthGrid.cellWidth >= 120
    // Space between a cell's edge and its text.
    readonly property real cellPadding: 3
    readonly property real dayNumberHeight: Math.ceil(dayNumberMetrics.height) + 2
    FontMetrics {
        id: dayNumberMetrics
        font.pixelSize: Kirigami.Theme.defaultFont.pixelSize * 1.35
    }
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
            if (view === "more") {
                calendar.panelOpen = false;
                for (let i = 0; i < dayRepeater.count; ++i) {
                    const cell = dayRepeater.itemAt(i);
                    if (cell && calendar.sameDay(cell.day, calendar.selectedDate)) {
                        dayMore.openFor(cell.day, cell);
                        calendar.demoMoreShown = true;
                    }
                }
            }
            if ((view === "card" || view === "edit" || view === "cardtime") && parts.length > 2) {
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
                            demoCardBody.editingTime = view === "cardtime";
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
        taskActions ? "| panel " + taskActions.panelPosition + ", weeks " + taskActions.monthWeeks + ", month text " + taskActions.monthText + ", day view " + taskActions.defaultDayView : "")

    Connections {
        target: root

        function onExpandedChanged() {
            if (root.expanded) {
                calendar.keyboardSelecting = false;
                calendar.goToToday();
                calendar.forceActiveFocus();
            }
        }
    }

    // ------------------------------------------------------------ keyboard

    // Arrow keys move the selected day, Enter opens it, Escape closes the
    // day panel, Ctrl+Z undoes the last delete. Page Up / Page Down turn the
    // month, T goes to today, N opens the quick-add field.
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
            keyboardSelecting = true;
            event.accepted = true;
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            panelOpen = true;
            event.accepted = true;
        } else if (event.key === Qt.Key_Escape && panelOpen) {
            panelOpen = false;
            event.accepted = true;
        } else if (event.key === Qt.Key_PageUp || event.key === Qt.Key_PageDown) {
            if (event.key === Qt.Key_PageUp) {
                calendarBackend.previousMonth();
            } else {
                calendarBackend.nextMonth();
            }
            event.accepted = true;
        } else if (event.key === Qt.Key_T && event.modifiers === Qt.NoModifier) {
            calendarBackend.resetToToday();
            selectedDate = today;
            event.accepted = true;
        } else if (event.key === Qt.Key_N && event.modifiers === Qt.NoModifier && taskActions !== null) {
            panelOpen = true;
            dayView = "list";
            quickAdd.focusField();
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
            // getTime(): numbers, so the comparison never turns into NaN.
            return a.startDateTime.getTime() - b.startDateTime.getTime() || a.endDateTime.getTime() - b.endDateTime.getTime() || a.title.localeCompare(b.title);
        });
        c.days[dayKey] = list;
        return list;
    }

    // Entries of a day cell: overdue tasks are folded into one line on today.
    function cellEntries(day) {
        const all = eventsOf(day);
        const spans = weekSpans(day);
        const current = all.filter(ev => !isOverdueOn(ev, day) && !spans.keys[entryKey(ev)]);
        // One-off entries first, then recurring meetings (when they are
        // muted), then cancelled meetings and done tasks at the bottom.
        const live = current.filter(ev => !isDimmed(ev));
        const recurring = ev => muteRecurring && kindOf(ev) === 1 && taskActions.isRecurring(ev.title, ev.endDateTime);
        let ordered = live.filter(ev => !recurring(ev)).concat(live.filter(recurring), current.filter(ev => isDimmed(ev)));
        if (sameDay(day, today)) {
            // Today: the meeting running or next first, then the tasks, then the
            // other meetings still to come, then the ones that have ended (round six).
            const next = nextMeeting();
            const nextKey = next ? entryKey(next) : "";
            const isNext = ev => entryKey(ev) === nextKey;
            const ended = ev => kindOf(ev) === 1 && !ev.isAllDay && ev.endDateTime <= today;
            const rest = ordered.filter(ev => !isNext(ev) && kindOf(ev) !== 2 && !isDimmed(ev));
            ordered = live.filter(isNext).concat(live.filter(ev => kindOf(ev) === 2),
                                                 rest.filter(ev => !ended(ev)), rest.filter(ended),
                                                 current.filter(ev => isDimmed(ev)));
        }
        const overdue = all.filter(ev => isOverdueOn(ev, day)).length;
        // Multi-day bars come first (as empty slots: the bar is drawn over
        // the week), so a bar stays on one line across its days.
        const slots = [];
        for (let i = 0; i < spans.slotsOn; ++i) {
            slots.push({ spanSlot: true, occupied: spans.occupied[i] === true });
        }
        return slots.concat(overdue > 0 ? [{ overdueCount: overdue }] : [], ordered);
    }

    // An event that covers more than one day is drawn as one bar per week.
    function isMultiDay(ev) {
        if (kindOf(ev) === 2) {
            return false;
        }
        return ev.isAllDay ? !sameDay(ev.startDateTime, ev.endDateTime) : ev.endDateTime - ev.startDateTime >= 86400000;
    }

    // First day of the week that holds @p day (as the grid lays weeks out).
    function weekStartOf(day) {
        return addDays(startOfDay(day), -((day.getDay() - calendarBackend.firstDayOfWeek + 7) % 7));
    }

    // Bars of the week holding @p day: each multi-day event gets the lowest
    // line that is free on all its days of this week.
    // Returns { bars: [{ev, slot, column, span}], keys: {entryKey: true}, slotsOn (for @p day) }.
    function weekSpans(day) {
        eventsRevision; // dependency
        const c = freshCache();
        const start = weekStartOf(day);
        const weekKey = "w" + start.getTime();
        let week = c.days[weekKey];
        if (week === undefined) {
            const found = {};
            const order = [];
            for (let i = 0; i < 7; ++i) {
                for (const ev of eventsOf(addDays(start, i))) {
                    if (!isMultiDay(ev)) {
                        continue;
                    }
                    const key = entryKey(ev);
                    if (!found[key]) {
                        found[key] = { ev: ev, column: i, span: 0 };
                        order.push(found[key]);
                    }
                    found[key].span = i - found[key].column + 1;
                }
            }
            order.sort((a, b) => a.column - b.column || b.span - a.span);
            const used = []; // used[slot][column]
            const perDay = [0, 0, 0, 0, 0, 0, 0];
            for (const bar of order) {
                let slot = 0;
                while (used[slot] && used[slot].slice(bar.column, bar.column + bar.span).some(x => x)) {
                    slot++;
                }
                used[slot] = used[slot] || [false, false, false, false, false, false, false];
                for (let i = bar.column; i < bar.column + bar.span; ++i) {
                    used[slot][i] = true;
                    perDay[i] = Math.max(perDay[i], slot + 1);
                }
                bar.slot = slot;
            }
            const keys = {};
            for (const bar of order) {
                keys[entryKey(bar.ev)] = true;
            }
            // Lines a day keeps free: up to its highest bar.
            week = { bars: order, keys: keys, perDay: perDay, used: used };
            c.days[weekKey] = week;
        }
        const column = (day.getDay() - calendarBackend.firstDayOfWeek + 7) % 7;
        // Per line: whether a bar crosses this day there (else the line is only kept free).
        const occupied = week.used.slice(0, week.perDay[column]).map(u => u[column]);
        return { bars: week.bars, keys: week.keys, slotsOn: week.perDay[column], occupied: occupied };
    }

    function luminance(c) {
        // Calendar colours arrive as strings ("#3daee9"); read them as colours.
        const col = typeof c === "string" ? Qt.color(c) : c;
        const ch = v => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4);
        return 0.2126 * ch(col.r) + 0.7152 * ch(col.g) + 0.0722 * ch(col.b);
    }

    function contrast(a, b) {
        const la = luminance(a), lb = luminance(b);
        return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05);
    }

    // The calendar colour as text, lifted towards the text colour until it
    // reads on the cell (4.5:1).
    function readable(c, background) {
        let out = typeof c === "string" ? Qt.color(c) : c;
        for (let t = 0.1; contrast(out, background) < 4.5 && t <= 1.0; t += 0.1) {
            out = Kirigami.ColorUtils.tintWithAlpha(c, Kirigami.Theme.textColor, t);
        }
        return out;
    }

    // Like readable(), but on two surfaces at once: a list row's plain
    // background and its hover/unfolded tint.
    function readableOnBoth(c, a, b) {
        let out = typeof c === "string" ? Qt.color(c) : c;
        for (let t = 0.1; (contrast(out, a) < 4.5 || contrast(out, b) < 4.5) && t <= 1.0; t += 0.1) {
            out = Kirigami.ColorUtils.tintWithAlpha(c, Kirigami.Theme.textColor, t);
        }
        return out;
    }
    // The tint a hovered or unfolded list row gets (worst case for text on it).
    readonly property color rowTint: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.highlightColor, 0.3)
    readonly property color overdueText: readableOnBoth(Kirigami.Theme.negativeTextColor, Kirigami.Theme.backgroundColor, rowTint)

    function textOnFill(c) {
        return contrast(Qt.color("#141414"), c) >= contrast(Qt.color("#ffffff"), c) ? "#141414" : "#ffffff";
    }

    // Time in the user's locale without seconds ("9:30 AM", "09:30").
    function shortTime(d) {
        return d.toLocaleTimeString(Qt.locale(), Locale.ShortFormat);
    }

    // [PIMEventsPlugin] dateFormat (Settings → Dates); bindings that write
    // dates read it so they follow a change at once.
    readonly property string dateSetting: taskActions ? taskActions.dateFormat : ""

    // Short date in the chosen format ("17 Dec", "12/17", …), with the year
    // when it is not this year, unless compact (narrow columns).
    function formatShortDate(d, compact) {
        const otherYear = !compact && d.getFullYear() !== new Date().getFullYear();
        const format = dateSetting !== undefined && taskActions ? taskActions.shortDateFormat(otherYear)
                                                                : Qt.locale().dateFormat(Locale.ShortFormat).replace(/[./ ]*Y{2,4}[./ ]*/i, '');
        return d.toLocaleDateString(Qt.locale(), format);
    }

    // "Thursday, 17 December" or "Thursday, December 17", as the chosen format
    // orders day and month; the year only when it is not this year.
    function longDate(d, abbreviated) {
        const otherYear = d.getFullYear() !== new Date().getFullYear();
        const format = dateSetting !== undefined && taskActions ? taskActions.longDateFormat(abbreviated, otherYear)
                                                                : (abbreviated ? "ddd, d MMM" : "dddd, d MMMM") + (otherYear ? " yyyy" : "");
        return d.toLocaleDateString(Qt.locale(), format);
    }

    function toggleDone(ev, done) {
        const pending = Object.assign({}, pendingDone);
        pending[entryKey(ev)] = done;
        pendingDone = pending;
        act(() => taskActions.setCompleted(ev.title, ev.endDateTime, done));
    }

    // How many entries fit into @p available pixels; the last line is kept
    // for "+N" when not all of them fit.
    function fitCount(entries, available) {
        const heightOf = ev => ev.overdueCount === undefined && ev.spanSlot === undefined && kindOf(ev) === 2 ? taskLineHeight : lineHeight;
        let total = 0;
        for (const ev of entries) {
            total += heightOf(ev);
        }
        if (total <= available) {
            return entries.length;
        }
        // Not all fit: keep one line for "+N", which is always shown.
        let used = lineHeight;
        let n = 0;
        while (n < entries.length && used + heightOf(entries[n]) <= available) {
            used += heightOf(entries[n]);
            n++;
        }
        return n;
    }

    // The calendar colour (or text colour) moved towards the background as
    // far as it can while it still reads at 4.5:1: recurring meetings and
    // secondary text recede without going under the contrast line.
    function dimmedReadable(c, background) {
        let out = readable(c, background);
        for (let t = 0.05; t <= 0.6; t += 0.05) {
            const next = Kirigami.ColorUtils.tintWithAlpha(readable(c, background), background, t);
            if (contrast(next, background) < 4.8) {
                break;
            }
            out = next;
        }
        return out;
    }

    // The meeting the header strip offers: the one running now, or the next
    // one today (a running one gives way 10 minutes before the next starts).
    function nextMeeting() {
        eventsRevision;
        const now = today;
        const timed = eventsOf(now).filter(ev => kindOf(ev) === 1 && !ev.isAllDay && !isDimmed(ev) && ev.endDateTime > now);
        timed.sort((a, b) => a.startDateTime - b.startDateTime);
        const running = timed.filter(ev => ev.startDateTime <= now);
        const upcoming = timed.find(ev => ev.startDateTime > now);
        if (upcoming && (running.length === 0 || upcoming.startDateTime - now <= 10 * 60000)) {
            return upcoming;
        }
        return running.length > 0 ? running[running.length - 1] : null;
    }

    // Runs a change and keeps it for Retry.
    function act(change) {
        lastAction = change;
        change();
    }

    // "2 tasks open today" for today's panel (setting showNext).
    function nextSummary() {
        const now = today;
        const events = eventsOf(now);
        const timed = events.filter(ev => kindOf(ev) === 1 && !ev.isAllDay && !isDimmed(ev));
        const running = timed.find(ev => ev.startDateTime <= now && ev.endDateTime > now);
        const upcoming = timed.filter(ev => ev.startDateTime > now).sort((a, b) => a.startDateTime - b.startDateTime)[0];
        const openTasks = events.filter(ev => kindOf(ev) === 2 && !isDone(ev)).length;
        // The next meeting itself is in the header strip.
        if (openTasks > 0) {
            return i18ncp("@info", "%1 task open today", "%1 tasks open today", openTasks);
        }
        return upcoming || running ? "" : i18nc("@info", "No more meetings today");
    }

    // ---- details and editing (EventCard, EntryDetails)

    // "Tuesday, 15 December · 12:00 PM – 1:00 PM", "… · All day", "Due …".
    function whenText(ev, onDay) {
        const date = longDate(kindOf(ev) === 2 ? ev.endDateTime : ev.startDateTime, false);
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
            return { text: i18nc("@info meeting ended at", "Ended %1", shortTime(ev.endDateTime)), urgent: false, ended: true };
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

    // Opens the day panel on the entry's day with the entry unfolded. With
    // @p toEdit ("Edit…"), the row is scrolled to, highlighted for a moment
    // and its title is ready to type.
    function editEntry(ev, onDay, toEdit) {
        selectedDate = onDay;
        dayView = "list";
        panelOpen = true;
        editRequested = toEdit === true;
        revealKey = toEdit === true ? entryKey(ev) : "";
        expandedKey = entryKey(ev);
    }

    function moveTaskTo(ev, date) {
        act(() => taskActions.moveTask(ev.title, ev.endDateTime, date));
    }

    // "Tomorrow", "today" or the short date, for the action bar.
    function dayWord(d) {
        const days = Math.round((startOfDay(d) - startOfDay(today)) / 86400000);
        return days === 0 ? i18nc("@info moved to", "today") : days === 1 ? i18nc("@info moved to", "tomorrow") : formatShortDate(d);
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
            messageBar.show(i18nc("@info", "Could not save “%1”: %2", title, message), false, calendar.lastAction);
        }
        function onDeleted(title: string) {
            messageBar.show(i18nc("@info", "Deleted “%1”", title), true);
        }
        function onTaskChanged(title: string, action: string, date: date) {
            const text = action === "done" ? i18nc("@info", "Marked “%1” done", title)
                : action === "notDone" ? i18nc("@info", "Marked “%1” not done", title)
                : action === "movedMany" ? i18ncp("@info", "Moved %1 task to %2", "Moved %1 tasks to %2", Number(title), calendar.dayWord(date))
                : i18nc("@info", "Moved “%1” to %2", title, calendar.dayWord(date));
            messageBar.show(text, true);
        }
        function onCreated(title: string, start: date, hasTime: bool) {
            messageBar.show(hasTime ? i18nc("@info", "Added “%1” on %2 at %3", title, calendar.formatShortDate(start), calendar.shortTime(start))
                                    : i18nc("@info", "Added “%1” on %2", title, calendar.formatShortDate(start)), true);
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
                id: monthHeading
                Layout.fillWidth: true
                // The month's name is never cut first: the strip beside it gives way.
                Layout.minimumWidth: Math.min(implicitWidth, Kirigami.Units.gridUnit * 12)
                Layout.leftMargin: Kirigami.Units.largeSpacing
                level: 1
                text: calendarBackend.monthName + " " + calendarBackend.year
                textFormat: Text.PlainText
                elide: Text.ElideRight
            }

            // The meeting running now or next today, with Join: one click
            // from the open popup. The space is always kept, so nothing
            // moves when a meeting comes or goes.
            Item {
                id: nextStrip

                readonly property var meeting: calendar.nextMeeting()
                readonly property string meetingKey: meeting ? calendar.entryKey(meeting) : ""
                property var details: null

                Layout.preferredWidth: Kirigami.Units.gridUnit * 20
                Layout.maximumWidth: Kirigami.Units.gridUnit * 20
                Layout.minimumWidth: Kirigami.Units.gridUnit * 8
                Layout.fillHeight: true

                onMeetingKeyChanged: {
                    details = null;
                    if (meeting && calendar.taskActions) {
                        calendar.taskActions.requestDetails(meeting.title, meeting.endDateTime);
                    }
                }
                Connections {
                    target: calendar.taskActions
                    function onDetailsReady(title: string, endMs: real, d: var) {
                        if (nextStrip.meeting && title === nextStrip.meeting.title && endMs === nextStrip.meeting.endDateTime.getTime()) {
                            nextStrip.details = d;
                        }
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.topMargin: 2
                    anchors.bottomMargin: 2
                    visible: nextStrip.meeting !== null
                    radius: Kirigami.Units.cornerRadius
                    color: calendar.todayColor

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Kirigami.Units.largeSpacing
                        anchors.rightMargin: 3
                        spacing: Kirigami.Units.smallSpacing

                        Rectangle {
                            implicitWidth: Kirigami.Units.smallSpacing * 2
                            implicitHeight: implicitWidth
                            radius: width / 2
                            color: nextStrip.meeting && nextStrip.meeting.eventColor ? nextStrip.meeting.eventColor : Kirigami.Theme.highlightColor
                        }
                        PlasmaComponents.Label {
                            id: nextTitle
                            Layout.fillWidth: true
                            readonly property var when: nextStrip.meeting ? calendar.startsIn(nextStrip.meeting) : ({ text: "" })
                            text: nextStrip.meeting ? nextStrip.meeting.title : ""
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            Accessible.role: Accessible.Button
                            Accessible.name: i18nc("@info:accessible", "Next meeting: %1, %2", text, when.text)
                            HoverHandler {
                                id: nextHover
                                cursorShape: Qt.PointingHandCursor
                            }
                            TapHandler {
                                onTapped: calendar.editEntry(nextStrip.meeting, calendar.today)
                            }
                            PlasmaComponents.ToolTip.text: text
                            PlasmaComponents.ToolTip.visible: nextTitle.truncated && nextHover.hovered
                        }
                        PlasmaComponents.Label {
                            text: nextTitle.when.text
                            color: nextTitle.when.urgent ? calendar.readable(Kirigami.Theme.negativeTextColor, calendar.todayColor) : calendar.dimmedReadable(Kirigami.Theme.textColor, calendar.todayColor)
                            font.weight: nextTitle.when.urgent ? Font.DemiBold : Font.Normal
                            textFormat: Text.PlainText
                        }
                        JoinButton {
                            visible: nextStrip.details !== null && nextStrip.details.joinUrl !== undefined && nextStrip.details.joinUrl !== ""
                            service: nextStrip.details ? nextStrip.details.joinService || "" : ""
                            url: nextStrip.details ? nextStrip.details.joinUrl || "" : ""
                        }
                    }
                }
            }

            // Opens the day panel on the selected day with the quick-add field.
            PlasmaComponents.ToolButton {
                text: i18nc("@action:button Add event", "Add…")
                icon.name: "list-add"
                // A narrow popup keeps only the icon.
                display: calendar.width < Kirigami.Units.gridUnit * 44 ? QQC2.AbstractButton.IconOnly : QQC2.AbstractButton.TextBesideIcon
                enabled: calendar.taskActions !== null
                onClicked: {
                    calendar.panelOpen = true;
                    calendar.dayView = "list";
                    quickAdd.focusField();
                }
                PlasmaComponents.ToolTip.text: i18nc("@info:tooltip", "Add an event or task to the selected day")
                PlasmaComponents.ToolTip.visible: hovered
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
                    color: index === calendar.todayColumn ? calendar.readable(Kirigami.Theme.highlightColor, Kirigami.Theme.backgroundColor) : calendar.dimmedReadable(Kirigami.Theme.textColor, Kirigami.Theme.backgroundColor)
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

            // The wheel turns the month, as in the stock clock. Deltas add up to
            // one notch (120) first, so a touchpad does not race through months.
            WheelHandler {
                property real pending: 0
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                onWheel: event => {
                    pending += event.angleDelta.y !== 0 ? event.angleDelta.y : -event.angleDelta.x;
                    if (pending >= 120) {
                        pending = 0;
                        calendarBackend.previousMonth();
                    } else if (pending <= -120) {
                        pending = 0;
                        calendarBackend.nextMonth();
                    }
                }
            }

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
                // The first day shown (top left).
                readonly property date firstShown: calendar.addDays(new Date(calendarBackend.year, calendarBackend.month - 1, 1), skippedCells - leadingDays)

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
                        readonly property bool isSelected: (calendar.dayPanelShown || (calendar.keyboardSelecting && calendar.activeFocus)) && calendar.sameDay(day, calendar.selectedDate)
                        readonly property var entries: {
                            model.eventCount; // dependency on the model's change signals
                            model.eventColor;
                            return calendar.cellEntries(day);
                        }
                        readonly property int shownCount: calendar.fitCount(entries, height - dayNumber.height - 2)
                        // Entries not shown: bars that did not fit count, free lines kept
                        // for bars do not.
                        readonly property int hiddenCount: entries.slice(shownCount).filter(e => e.spanSlot === undefined || e.occupied).length

                        visible: index >= monthGrid.skippedCells && index < monthGrid.skippedCells + monthGrid.weekRows * 7
                        width: monthGrid.cellWidth
                        height: monthGrid.cellHeight
                        color: isToday ? calendar.todayColor : inMonth ? calendar.cellColor : calendar.otherMonthColor
                        Accessible.role: Accessible.Button
                        Accessible.name: day.toLocaleDateString(Qt.locale(), Locale.LongFormat) + (isToday ? ", " + i18nc("@info:accessible", "today") : "")
                            + ", " + i18ncp("@info:accessible", "%1 entry", "%1 entries", calendar.eventsOf(day).length)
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
                            onTapped: {
                                calendar.keyboardSelecting = false;
                                calendar.selectDay(cell.day);
                            }
                        }

                        Column {
                            id: cellColumn
                            anchors.fill: parent
                            anchors.leftMargin: calendar.cellPadding
                            anchors.rightMargin: calendar.cellPadding
                            spacing: 0

                            readonly property date lineDay: cell.day
                            readonly property color lineBackground: cell.color
                            readonly property real lineWidth: cellColumn.width
                            readonly property bool lineTimes: calendar.cellTimes

                            Row {
                                id: dayNumber

                                height: calendar.dayNumberHeight
                                leftPadding: 1
                                spacing: Kirigami.Units.smallSpacing

                                PlasmaComponents.Label {
                                    id: dayNumberLabel
                                    text: cell.model.dayNumber
                                    font.pixelSize: Kirigami.Theme.defaultFont.pixelSize * 1.35
                                    font.bold: cell.isToday
                                    // Neighbouring months: a dimmer number on a dimmer surface.
                                    color: cell.isToday ? calendar.todayAccent : cell.inMonth ? Kirigami.Theme.textColor : calendar.dimmedReadable(Kirigami.Theme.textColor, calendar.otherMonthColor)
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
                                    color: calendar.dimmedReadable(Kirigami.Theme.textColor, cell.color)
                                    textFormat: Text.PlainText
                                }
                            }

                            Repeater {
                                model: cell.entries.slice(0, cell.shownCount)

                                delegate: entryLineComponent
                            }

                            // Opens every entry of the day over the cell (round six).
                            QQC2.AbstractButton {
                                id: moreEntries
                                visible: cell.hiddenCount > 0
                                height: calendar.lineHeight
                                leftPadding: 3
                                rightPadding: 3
                                hoverEnabled: true
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: i18ncp("@action:button", "Show %1 more entry on %2", "Show %1 more entries on %2", cell.hiddenCount,
                                                        cell.day.toLocaleDateString(Qt.locale(), Locale.LongFormat))
                                contentItem: PlasmaComponents.Label {
                                    text: i18nc("@label more entries in a day cell", "+%1 more", cell.hiddenCount)
                                    font.pixelSize: calendar.monthFontSize
                                    font.underline: moreEntries.hovered || moreEntries.activeFocus
                                    color: moreEntries.hovered ? calendar.readable(Kirigami.Theme.highlightColor, cell.color) : calendar.dimmedReadable(Kirigami.Theme.textColor, cell.color)
                                    verticalAlignment: Text.AlignVCenter
                                    textFormat: Text.PlainText
                                }
                                onClicked: dayMore.openFor(cell.day, cell)
                            }
                        }
                    }
                }
            }

            // Multi-day events: one bar across their days of each week, laid
            // over the free lines the cells keep for them.
            Repeater {
                model: monthGrid.weekRows

                delegate: Item {
                    id: weekBars

                    required property int index
                    readonly property date weekStart: calendar.addDays(monthGrid.firstShown, index * 7)
                    readonly property var bars: {
                        calendar.eventsRevision;
                        return calendar.weekSpans(weekStart).bars;
                    }

                    x: 0
                    y: index * (monthGrid.cellHeight + monthGrid.spacing)
                    width: monthGrid.width
                    height: monthGrid.cellHeight
                    z: 3

                    Repeater {
                        model: weekBars.bars

                        delegate: Item {
                            id: bar

                            required property var modelData

                            // What the entry line reads from its parent.
                            readonly property date lineDay: calendar.addDays(weekBars.weekStart, modelData.column)
                            readonly property color lineBackground: calendar.cellColor
                            readonly property real lineWidth: width

                            x: modelData.column * (monthGrid.cellWidth + monthGrid.spacing) + calendar.cellPadding
                            y: calendar.dayNumberHeight + modelData.slot * calendar.lineHeight
                            width: modelData.span * (monthGrid.cellWidth + monthGrid.spacing) - monthGrid.spacing - 2 * calendar.cellPadding
                            height: calendar.lineHeight
                            // Only where the cells have room for the line (else "+N" counts it).
                            visible: y + height <= monthGrid.cellHeight - calendar.lineHeight

                            Repeater {
                                model: [bar.modelData.ev]
                                delegate: entryLineComponent
                            }
                        }
                    }
                }
            }
        }

        // First run: no calendar chosen yet. Laid over the top of the month
        // (nothing moves when it goes away).
        Rectangle {
            id: firstRunBanner

            property int chosen: -1
            function check() {
                chosen = calendar.taskActions ? calendar.taskActions.chosenCalendarCount() : -1;
            }
            Component.onCompleted: check()
            Connections {
                target: root
                function onExpandedChanged() {
                    firstRunBanner.check();
                }
            }

            visible: chosen === 0 && (calendar.taskActions.demoState === "" || calendar.taskActions.demoState === "firstrun")
            z: 6
            anchors {
                top: gridBackground.top
                left: gridBackground.left
                right: gridBackground.right
                margins: Kirigami.Units.largeSpacing
            }
            height: bannerRow.implicitHeight + Kirigami.Units.smallSpacing * 2
            radius: Kirigami.Units.cornerRadius
            color: Kirigami.Theme.backgroundColor
            border.color: Kirigami.Theme.highlightColor

            RowLayout {
                id: bannerRow
                anchors.fill: parent
                anchors.margins: Kirigami.Units.smallSpacing
                anchors.leftMargin: Kirigami.Units.largeSpacing
                Kirigami.Icon {
                    source: "view-calendar"
                    implicitWidth: Kirigami.Units.iconSizes.smallMedium
                    implicitHeight: implicitWidth
                }
                PlasmaComponents.Label {
                    Layout.fillWidth: true
                    text: i18nc("@info", "No calendars chosen yet: the month shows no events or tasks.")
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }
                PlasmaComponents.Button {
                    text: i18nc("@action:button", "Choose calendars…")
                    icon.name: "configure"
                    onClicked: Plasmoid.internalAction("configure").trigger()
                }
            }
        }

        // A calendar account that stopped syncing (the Google resource stays
        // "Ready" while every fetch fails). Laid over the top of the month
        // like the first-run banner; it goes away by itself after a clean sync.
        Rectangle {
            id: accountBanner

            readonly property var problems: calendar.accountWatch ? calendar.accountWatch.problems : []

            // Fresh data when the person looks: sync the shown calendars on open
            // (at most every 5 minutes; Akonadi's own interval check is unreliable).
            Connections {
                target: root
                function onExpandedChanged() {
                    if (root.expanded && calendar.accountWatch) {
                        calendar.accountWatch.refreshCalendars();
                    }
                }
            }
            readonly property var problem: problems.length > 0 ? problems[0] : null

            visible: problem !== null && !firstRunBanner.visible
            z: 6
            // Over the month only: the day panel (over the month on the right)
            // keeps its quick-add field reachable.
            anchors {
                top: gridBackground.top
                left: gridBackground.left
                right: gridBackground.right
                rightMargin: (calendar.dayPanelShown && !calendar.leftPanel ? dayPanel.width : 0) + Kirigami.Units.largeSpacing
                margins: Kirigami.Units.largeSpacing
            }
            height: accountRow.implicitHeight + Kirigami.Units.smallSpacing * 2
            radius: Kirigami.Units.cornerRadius
            color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.neutralTextColor, 0.12)
            border.color: Kirigami.Theme.neutralTextColor

            Accessible.role: Accessible.AlertMessage
            Accessible.name: accountTitle.text + ". " + accountReason.text

            RowLayout {
                id: accountRow
                anchors.fill: parent
                anchors.margins: Kirigami.Units.smallSpacing
                anchors.leftMargin: Kirigami.Units.largeSpacing
                spacing: Kirigami.Units.largeSpacing
                Kirigami.Icon {
                    source: "dialog-warning"
                    implicitWidth: Kirigami.Units.iconSizes.smallMedium
                    implicitHeight: implicitWidth
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    PlasmaComponents.Label {
                        id: accountTitle
                        Layout.fillWidth: true
                        text: accountBanner.problem
                            ? (accountBanner.problems.length > 1
                               ? i18ncp("@info %1 is an account name", "%2 and %1 more account are not updating", "%2 and %1 more accounts are not updating", accountBanner.problems.length - 1, accountBanner.problem.name)
                               : i18nc("@info %1 is an account name", "%1 is not updating", accountBanner.problem.name))
                            : ""
                        font.weight: Font.DemiBold
                        elide: Text.ElideMiddle
                        textFormat: Text.PlainText
                    }
                    PlasmaComponents.Label {
                        id: accountReason
                        Layout.fillWidth: true
                        text: accountBanner.problem
                            ? i18nc("@info %1 date, %2 reason given by the account", "Since %1: %2. The calendar shows what it had before.",
                                    calendar.formatShortDate(accountBanner.problem.since), accountBanner.problem.message)
                            : ""
                        color: calendar.mutedTextColor
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                    }
                }
                PlasmaComponents.Button {
                    text: accountBanner.problem && accountBanner.problem.signIn
                        ? i18nc("@action:button", "Sign in again…")
                        : i18nc("@action:button", "Open account settings…")
                    icon.name: accountBanner.problem && accountBanner.problem.signIn ? "im-user-online" : "configure"
                    onClicked: {
                        root.expanded = false;
                        calendar.accountWatch.fix(accountBanner.problem.id);
                    }
                }
                PlasmaComponents.ToolButton {
                    icon.name: "window-close"
                    display: PlasmaComponents.AbstractButton.IconOnly
                    text: i18nc("@action:button", "Hide until it happens again")
                    Accessible.name: text
                    PlasmaComponents.ToolTip.text: text
                    PlasmaComponents.ToolTip.visible: hovered
                    PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
                    onClicked: calendar.accountWatch.hide(accountBanner.problem.id)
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

                // Date, List / Timeline and Close on one row.
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: Kirigami.Units.largeSpacing
                    Layout.rightMargin: Kirigami.Units.smallSpacing
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    spacing: Kirigami.Units.smallSpacing

                    Kirigami.Heading {
                        id: dayHeading
                        Layout.fillWidth: true
                        level: 3
                        font.weight: Font.Bold
                        // The long date when it fits, else the short one.
                        readonly property string longText: calendar.longDate(calendar.selectedDate, false)
                        text: longMetrics.width <= width ? longText : calendar.longDate(calendar.selectedDate, true)
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        Accessible.name: longText
                        TextMetrics {
                            id: longMetrics
                            font: dayHeading.font
                            text: dayHeading.longText
                        }
                    }

                    // List / Timeline as one segmented control.
                    QQC2.ButtonGroup {
                        id: viewGroup
                    }
                    Row {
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

                // Setting "Show the next meeting and open tasks" (off by default).
                PlasmaComponents.Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: Kirigami.Units.largeSpacing
                    Layout.rightMargin: Kirigami.Units.largeSpacing
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    visible: calendar.showNext && calendar.sameDay(calendar.selectedDate, calendar.today) && text !== ""
                    text: {
                        calendar.eventsRevision;
                        return calendar.nextSummary();
                    }
                    font.weight: Font.DemiBold
                    color: calendar.readable(Kirigami.Theme.highlightColor, Kirigami.Theme.backgroundColor)
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }

                QuickAdd {
                    id: quickAdd
                    Layout.fillWidth: true
                    Layout.margins: Kirigami.Units.smallSpacing
                    Layout.leftMargin: Kirigami.Units.largeSpacing
                    Layout.rightMargin: Kirigami.Units.largeSpacing
                    view: calendar
                    visible: calendar.taskActions !== null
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
                            // Overdue tasks: the oldest due date first.
                            const overdue = all.filter(ev => calendar.isOverdueOn(ev, calendar.selectedDate)).sort((a, b) => a.endDateTime.getTime() - b.endDateTime.getTime());
                            return { list: current.concat(overdue), firstOverdue: overdue.length > 0 ? current.length : -1, overdue: overdue };
                        }
                        // Today only: past meetings recede, the next (or running) one is
                        // marked, and a "now" line sits between them (round six).
                        readonly property bool isToday: calendar.sameDay(calendar.selectedDate, calendar.today)
                        readonly property string nextKey: {
                            if (!isToday) {
                                return "";
                            }
                            const m = calendar.nextMeeting();
                            return m ? calendar.entryKey(m) : "";
                        }
                        // The row the "now" line goes above; after: below which row
                        // when every timed entry has passed. -1: no line.
                        readonly property var nowLine: {
                            if (!isToday) {
                                return { before: -1, after: -1 };
                            }
                            const now = calendar.today;
                            const count = entries.firstOverdue >= 0 ? entries.firstOverdue : entries.list.length;
                            let lastTimed = -1;
                            for (let i = 0; i < count; ++i) {
                                const ev = entries.list[i];
                                if (ev.isAllDay) {
                                    continue;
                                }
                                lastTimed = i;
                                const at = calendar.kindOf(ev) === 2 ? ev.endDateTime : ev.startDateTime;
                                if (at > now) {
                                    return { before: i, after: -1 };
                                }
                            }
                            return { before: -1, after: lastTimed };
                        }
                        // Overdue tasks "Move all to today" can move (not recurring ones).
                        readonly property var movableOverdue: entries.overdue.filter(ev => calendar.taskActions && !calendar.taskActions.isRecurring(ev.title, ev.endDateTime))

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
                                readonly property bool recurring: calendar.taskActions !== null && kind !== 0 && calendar.taskActions.isRecurring(modelData.title, modelData.endDateTime)
                                readonly property color calendarColor: modelData.eventColor || Kirigami.Theme.highlightColor
                                // Row buttons show on hover, keyboard focus or when unfolded; their space is always kept.
                                readonly property bool actionsShown: kind !== 0 && (hovered || activeFocus || expanded)
                                // Today: a meeting that has ended recedes (tasks stay as they
                                // are until ticked: they still need doing).
                                readonly property bool past: dayList.isToday && kind === 1 && hasTime && !dimmed && modelData.endDateTime <= calendar.today
                                readonly property bool isNext: dayList.nextKey !== "" && dayList.nextKey === calendar.entryKey(modelData)

                                // A click anywhere on the entry's line (not in its unfolded
                                // details, not on the checkbox) unfolds or folds it.
                                onClicked: {
                                    if (kind === 0) {
                                        return;
                                    }
                                    const p = summaryGrid.mapFromItem(row, pressX, pressY);
                                    if (p.y <= summaryGrid.height + Kirigami.Units.smallSpacing) {
                                        calendar.editRequested = false;
                                        calendar.expandedKey = expanded ? "" : calendar.entryKey(modelData);
                                    }
                                }

                                // "Edit…": scroll to the row and light it up for a moment.
                                function reveal() {
                                    if (expanded && calendar.revealKey === calendar.entryKey(modelData)) {
                                        calendar.revealKey = "";
                                        listView.positionViewAtIndex(index, ListView.Contain);
                                        flash.restart();
                                    }
                                }
                                onExpandedChanged: Qt.callLater(reveal)
                                Component.onCompleted: {
                                    Qt.callLater(reveal);
                                    // Just made with quick add: show where it landed.
                                    if (calendar.newTitle !== "" && modelData.title === calendar.newTitle) {
                                        calendar.newTitle = "";
                                        Qt.callLater(() => {
                                            listView.positionViewAtIndex(index, ListView.Contain);
                                            flash.restart();
                                        });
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
                                    visible: text !== "" && row.hovered && !row.expanded
                                }

                                // The next (or running) meeting today: a filled surface of
                                // its calendar's colour with a full outline.
                                Rectangle {
                                    parent: row.background
                                    anchors.fill: parent
                                    visible: row.isNext
                                    radius: Kirigami.Units.cornerRadius
                                    color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, row.calendarColor, 0.16)
                                    border.width: 1
                                    border.color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, row.calendarColor, 0.55)
                                }

                                Rectangle {
                                    id: flashRect
                                    parent: row.background
                                    anchors.fill: parent
                                    radius: Kirigami.Units.cornerRadius
                                    color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.highlightColor, 0.3)
                                    border.color: Kirigami.Theme.highlightColor
                                    border.width: 2
                                    opacity: 0
                                    SequentialAnimation {
                                        id: flash
                                        NumberAnimation { target: flashRect; property: "opacity"; to: 1; duration: 120 }
                                        PauseAnimation { duration: 900 }
                                        NumberAnimation { target: flashRect; property: "opacity"; to: 0; duration: 600 }
                                    }
                                }

                                contentItem: ColumnLayout {
                                    spacing: 0

                                    Loader {
                                        Layout.fillWidth: true
                                        Layout.bottomMargin: 2
                                        active: row.index === dayList.nowLine.before
                                        visible: active
                                        sourceComponent: nowLineComponent
                                    }

                                    // Group header above the first overdue task.
                                    ColumnLayout {
                                        visible: row.index === dayList.entries.firstOverdue
                                        Layout.fillWidth: true
                                        Layout.bottomMargin: Kirigami.Units.smallSpacing
                                        spacing: Kirigami.Units.smallSpacing

                                        Kirigami.Separator {
                                            Layout.fillWidth: true
                                        }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            PlasmaComponents.Label {
                                                Layout.fillWidth: true
                                                text: i18ncp("@title:group tasks past their due date", "%1 overdue task", "%1 overdue tasks", dayList.entries.overdue.length)
                                                font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                                                font.weight: Font.DemiBold
                                                color: calendar.overdueText
                                                textFormat: Text.PlainText
                                            }
                                            PlasmaComponents.ToolButton {
                                                visible: dayList.movableOverdue.length > 1
                                                text: i18nc("@action:button", "Move all to today")
                                                icon.name: "go-jump-today"
                                                font: Kirigami.Theme.smallFont
                                                onClicked: {
                                                    const tasks = dayList.movableOverdue;
                                                    const target = calendar.startOfDay(calendar.today);
                                                    calendar.act(() => calendar.taskActions.moveTasks(tasks.map(t => t.title), tasks.map(t => t.endDateTime), target));
                                                }
                                            }
                                        }
                                    }

                                    GridLayout {
                                        id: summaryGrid
                                        Layout.fillWidth: true
                                        columns: 4
                                        rows: 2
                                        rowSpacing: 0
                                        columnSpacing: Kirigami.Units.mediumSpacing

                                        HoverHandler {
                                            enabled: row.kind !== 0
                                            cursorShape: Qt.PointingHandCursor
                                        }

                                        // Start time on a pill of the calendar's colour ("All day"
                                        // for all-day events); the due date in red for overdue tasks.
                                        Item {
                                            Layout.row: 0
                                            Layout.column: 0
                                            Layout.preferredWidth: timeMetrics.width + Kirigami.Units.smallSpacing * 2
                                            Layout.preferredHeight: row.overdue ? overdueDate.implicitHeight : timePill.height
                                            Layout.alignment: Qt.AlignTop

                                            Rectangle {
                                                id: timePill
                                                visible: !row.overdue && (row.hasTime || row.kind !== 2)
                                                // One width for every pill (the column's), text centred,
                                                // so the left edges line up (round six).
                                                anchors.right: parent.right
                                                width: parent.width
                                                height: pillLabel.implicitHeight + 2
                                                radius: Kirigami.Units.cornerRadius
                                                color: row.dimmed || row.past ? Kirigami.ColorUtils.tintWithAlpha(row.calendarColor, Kirigami.Theme.backgroundColor, 0.65) : row.calendarColor

                                                PlasmaComponents.Label {
                                                    id: pillLabel
                                                    anchors.centerIn: parent
                                                    text: !row.hasTime ? i18nc("@label all-day entry", "All day")
                                                        : calendar.sameDay(row.modelData.startDateTime, calendar.selectedDate) ? calendar.shortTime(row.isTask ? row.modelData.endDateTime : row.modelData.startDateTime)
                                                        : calendar.formatShortDate(row.modelData.startDateTime, true)
                                                    font.pixelSize: row.hasTime ? Kirigami.Theme.defaultFont.pixelSize : Kirigami.Theme.smallFont.pixelSize
                                                    font.weight: Font.DemiBold
                                                    font.features: { "tnum": 1 }
                                                    color: calendar.textOnFill(timePill.color)
                                                    textFormat: Text.PlainText
                                                }
                                            }
                                            // Overdue: the due date with "overdue" right under it, both on
                                            // the title's first lines rather than at the bottom of the row.
                                            Column {
                                                id: overdueDate
                                                visible: row.overdue
                                                anchors.right: parent.right
                                                PlasmaComponents.Label {
                                                    anchors.right: parent.right
                                                    text: calendar.formatShortDate(row.modelData.endDateTime, true)
                                                    color: calendar.overdueText
                                                    font.weight: Font.DemiBold
                                                    textFormat: Text.PlainText
                                                }
                                                PlasmaComponents.Label {
                                                    anchors.right: parent.right
                                                    text: i18nc("@label task past its due date", "overdue")
                                                    color: calendar.overdueText
                                                    font: Kirigami.Theme.smallFont
                                                    textFormat: Text.PlainText
                                                }
                                            }
                                        }
                                        PlasmaComponents.Label {
                                            Layout.row: 1
                                            Layout.column: 0
                                            Layout.preferredWidth: timeMetrics.width + Kirigami.Units.smallSpacing * 2
                                            horizontalAlignment: Qt.AlignRight
                                            visible: text !== ""
                                            text: row.isTask || !row.hasTime ? ""
                                                : calendar.sameDay(row.modelData.endDateTime, calendar.selectedDate) ? calendar.shortTime(row.modelData.endDateTime)
                                                : calendar.formatShortDate(row.modelData.endDateTime, true)
                                            color: calendar.mutedTextColor
                                            font: Kirigami.Theme.smallFont
                                            rightPadding: Kirigami.Units.smallSpacing
                                            textFormat: Text.PlainText
                                        }

                                        // The task's checkbox, in the calendar's colour, level with the
                                        // title's first line (the owner, 2026-12-17: centred on the whole
                                        // row it lined up with nothing). Its cell spans what the title spans.
                                        Item {
                                            id: boxCell
                                            Layout.row: 0
                                            Layout.column: 1
                                            Layout.rowSpan: titleLabel.Layout.rowSpan
                                            Layout.fillHeight: true
                                            visible: row.isTask && calendar.taskActions !== null
                                            implicitWidth: 24
                                            implicitHeight: 24

                                            Rectangle {
                                                x: (parent.width - width) / 2
                                                y: Math.max(0, titleLabel.firstLineCentre - boxCell.y - height / 2)
                                                width: 16
                                                height: 16
                                                radius: 3
                                                readonly property color tone: calendar.readable(row.calendarColor, Kirigami.Theme.backgroundColor)
                                                color: row.done ? tone : rowBoxArea.containsMouse ? Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, tone, 0.3) : "transparent"
                                                border.width: rowBoxArea.containsMouse || rowBoxArea.activeFocus ? 2.5 : 2
                                                border.color: rowBoxArea.activeFocus ? Kirigami.Theme.focusColor : tone
                                                Kirigami.Icon {
                                                    anchors.fill: parent
                                                    anchors.margins: 1
                                                    visible: row.done
                                                    source: "checkmark"
                                                    isMask: true
                                                    color: Kirigami.Theme.backgroundColor
                                                }
                                            }
                                            MouseArea {
                                                id: rowBoxArea
                                                x: 0
                                                width: parent.width
                                                y: Math.max(0, titleLabel.firstLineCentre - boxCell.y - 12)
                                                height: 24
                                                hoverEnabled: true
                                                cursorShape: Qt.PointingHandCursor
                                                activeFocusOnTab: true
                                                Accessible.role: Accessible.CheckBox
                                                Accessible.checkable: true
                                                Accessible.checked: row.done
                                                Accessible.name: row.done
                                                    ? i18nc("@action:button", "Mark not done: %1", row.modelData.title)
                                                    : i18nc("@action:button", "Mark done: %1", row.modelData.title)
                                                onClicked: calendar.toggleDone(row.modelData, !row.done)
                                                Keys.onSpacePressed: calendar.toggleDone(row.modelData, !row.done)
                                            }
                                        }

                                        PlasmaComponents.Label {
                                            id: titleLabel
                                            // Centre of the first line, in the grid's coordinates: the
                                            // checkbox and ⋮ are placed on it.
                                            readonly property real firstLineCentre: y + (height - contentHeight) / 2 + contentHeight / Math.max(1, lineCount) / 2
                                            Layout.row: 0
                                            Layout.column: 2
                                            Layout.rowSpan: row.overdue ? 1 : 2
                                            Layout.fillWidth: true
                                            text: row.modelData.title
                                            font.strikeout: row.dimmed
                                            font.weight: row.expanded ? Font.DemiBold : Font.Normal
                                            color: row.dimmed || row.past ? calendar.dimmedReadable(Kirigami.Theme.textColor, Kirigami.Theme.backgroundColor) : Kirigami.Theme.textColor
                                            textFormat: Text.PlainText
                                            verticalAlignment: Text.AlignVCenter
                                            wrapMode: Text.Wrap
                                            // Unfolded: the whole title.
                                            maximumLineCount: row.expanded ? 50 : 2
                                            elide: Text.ElideRight
                                        }

                                        // Overdue tasks: Move to today / tomorrow under the title, always
                                        // shown (2026-12-17: kept for hover only, their reserved line read
                                        // as an empty gap, and touch never saw them).
                                        RowLayout {
                                            Layout.row: 1
                                            Layout.column: 2
                                            Layout.leftMargin: -Kirigami.Units.smallSpacing
                                            visible: row.overdue && !row.recurring
                                            spacing: 0

                                            PlasmaComponents.ToolButton {
                                                text: i18nc("@action:button move an overdue task", "To today")
                                                icon.name: "go-jump-today"
                                                font: Kirigami.Theme.smallFont
                                                onClicked: calendar.moveTaskTo(row.modelData, calendar.startOfDay(calendar.today))
                                                Accessible.name: i18nc("@action:button", "Move “%1” to today", row.modelData.title)
                                            }
                                            PlasmaComponents.ToolButton {
                                                text: i18nc("@action:button move an overdue task", "Tomorrow")
                                                font: Kirigami.Theme.smallFont
                                                onClicked: calendar.moveTaskTo(row.modelData, calendar.addDays(calendar.today, 1))
                                                Accessible.name: i18nc("@action:button", "Move “%1” to tomorrow", row.modelData.title)
                                            }
                                        }

                                        // ⋯ for the menu, shown on hover; its space is kept so titles do not move.
                                        // Level with the title's first line, like the checkbox.
                                        Item {
                                            id: moreCell
                                            Layout.row: 0
                                            Layout.column: 3
                                            Layout.rowSpan: titleLabel.Layout.rowSpan
                                            Layout.fillHeight: true
                                            implicitWidth: moreButton.implicitWidth
                                            implicitHeight: moreButton.implicitHeight
                                            visible: row.kind !== 0
                                            opacity: row.actionsShown ? 1 : 0
                                            enabled: row.actionsShown

                                            PlasmaComponents.ToolButton {
                                                id: moreButton
                                                y: titleLabel.firstLineCentre - moreCell.y - height / 2
                                                icon.name: "overflow-menu"
                                                display: QQC2.AbstractButton.IconOnly
                                                text: i18nc("@action:button", "More actions for “%1”", row.modelData.title)
                                                onClicked: entryMenu.openFor(row.modelData, calendar.selectedDate)
                                                PlasmaComponents.ToolTip.text: i18nc("@info:tooltip", "More actions")
                                                PlasmaComponents.ToolTip.visible: hovered
                                            }
                                        }
                                    }

                                    // Unfolded: details, each value editable in place.
                                    Loader {
                                        Layout.fillWidth: true
                                        Layout.topMargin: Kirigami.Units.smallSpacing
                                        // On the title's left edge, not under the time column.
                                        Layout.leftMargin: titleLabel.x
                                        active: row.expanded
                                        visible: active
                                        // Built in the background so the click is answered at once.
                                        asynchronous: true
                                        sourceComponent: EntryDetails {
                                            view: calendar
                                            entry: row.modelData
                                            day: calendar.selectedDate
                                            startEditing: calendar.editRequested
                                        }
                                    }

                                    Loader {
                                        Layout.fillWidth: true
                                        Layout.topMargin: 2
                                        active: row.index === dayList.nowLine.after
                                        visible: active
                                        sourceComponent: nowLineComponent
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
                            // The wider of a time and a date (overdue tasks show their
                            // date there), so a long date format fits the column.
                            readonly property string time: Qt.formatTime(new Date(2000, 11, 12, 12, 12))
                            readonly property string date: calendar.formatShortDate(new Date(2000, 11, 28), true)
                            text: dateWidth.width > timeWidth.width ? date : time
                        }
                        TextMetrics {
                            id: timeWidth
                            font: Kirigami.Theme.defaultFont
                            text: timeMetrics.time
                        }
                        TextMetrics {
                            id: dateWidth
                            font.family: Kirigami.Theme.defaultFont.family
                            font.pixelSize: Kirigami.Theme.defaultFont.pixelSize
                            font.weight: Font.DemiBold
                            text: timeMetrics.date
                        }
                    }
                    // -------------------------------------------------- day: timeline view

                    ColumnLayout {
                        id: timeline

                        spacing: 0

                        readonly property real hourHeight: Kirigami.Units.gridUnit * 1.6
                        // A block is at least one line of text tall (the panel's own text
                        // size, not the month's setting).
                        readonly property real blockMinHeight: Math.round(Kirigami.Theme.smallFont.pixelSize * 1.35) + 6
                        readonly property var all: calendar.eventsOf(calendar.selectedDate)
                        // All-day entries and tasks sit above the timeline; overdue tasks are left out.
                        readonly property var chips: all.filter(ev => !calendar.isOverdueOn(ev, calendar.selectedDate) && (ev.isAllDay || calendar.kindOf(ev) === 2))
                        readonly property var blocks: {
                            const dayStart = calendar.startOfDay(calendar.selectedDate);
                            // A block is never shorter than one line of text; for laying out
                            // columns it counts as tall as it is drawn, so short meetings
                            // followed closely by others go side by side instead of overlapping.
                            const minHours = blockMinHeight / hourHeight;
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
                        // Hours shown: from the hour of the first entry (or now, on today)
                        // to an hour after the last; 8 to 18 on an empty day. No empty hour
                        // at the top (round six).
                        readonly property bool isToday: calendar.sameDay(calendar.selectedDate, calendar.today)
                        readonly property real nowHour: (calendar.today - calendar.startOfDay(calendar.today)) / 3600000
                        readonly property int firstHour: {
                            const starts = blocks.map(b => b.start).concat(isToday ? [nowHour] : []);
                            return starts.length > 0 ? Math.max(0, Math.floor(Math.min(...starts))) : 8;
                        }
                        readonly property int lastHour: {
                            const ends = blocks.map(b => b.drawnEnd).concat(isToday ? [nowHour] : []);
                            return ends.length > 0 ? Math.min(24, Math.max(firstHour + 4, Math.ceil(Math.max(...ends)) + 1)) : 18;
                        }

                        Flow {
                            Layout.fillWidth: true
                            Layout.margins: Kirigami.Units.smallSpacing
                            visible: timeline.chips.length > 0
                            spacing: Kirigami.Units.smallSpacing / 2

                            readonly property date lineDay: calendar.selectedDate
                            readonly property color lineBackground: Kirigami.Theme.backgroundColor
                            // All-day entries and tasks: the whole width, one per line.
                            readonly property real lineWidth: timeline.width - Kirigami.Units.smallSpacing * 2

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
                            contentHeight: (timeline.lastHour - timeline.firstHour) * timeline.hourHeight
                            QQC2.ScrollBar.vertical: QQC2.ScrollBar {}

                            Component.onCompleted: scrollToDay()
                            Connections {
                                target: calendar
                                function onSelectedDateChanged() {
                                    timelineFlick.scrollToDay();
                                }
                            }
                            function scrollToDay() {
                                // The range starts an hour before the first entry; on today
                                // the view starts an hour before now.
                                const hour = timeline.isToday ? timeline.nowHour - 0.5 : timeline.firstHour;
                                contentY = Math.max(0, Math.min(contentHeight - height, (hour - timeline.firstHour) * timeline.hourHeight));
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
                                    model: timeline.lastHour - timeline.firstHour

                                    Item {
                                        id: hourRow
                                        required property int index
                                        readonly property int hour: timeline.firstHour + index
                                        y: index * timeline.hourHeight
                                        width: hoursArea.width
                                        height: timeline.hourHeight

                                        PlasmaComponents.Label {
                                            width: hoursArea.labelWidth - Kirigami.Units.smallSpacing
                                            horizontalAlignment: Text.AlignRight
                                            // The first hour's label sits inside the top edge.
                                            y: hourRow.index > 0 ? -height / 2 : 0
                                            text: Qt.formatTime(new Date(2000, 0, 1, hourRow.hour, 0), Qt.locale().timeFormat(Locale.ShortFormat))
                                            font: Kirigami.Theme.smallFont
                                            color: calendar.mutedTextColor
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
                                        y: (modelData.start - timeline.firstHour) * timeline.hourHeight + 1
                                        width: areaWidth / modelData.columns - 2
                                        height: Math.max(timeline.blockMinHeight, (modelData.end - modelData.start) * timeline.hourHeight - 2)
                                        radius: 2
                                        readonly property color baseColor: modelData.ev.eventColor || Kirigami.Theme.highlightColor
                                        // Cancelled: a washed-out fill and struck text, no transparency on the text.
                                        color: dimmed ? Kirigami.ColorUtils.tintWithAlpha(baseColor, Kirigami.Theme.backgroundColor, 0.6) : baseColor
                                        Accessible.role: Accessible.Button
                                        Accessible.name: blockLabel.text + (dimmed ? ", " + i18nc("@info:accessible", "cancelled") : "")
                                        // Keyboard: Tab reaches each block, Enter opens it, the menu key its menu.
                                        activeFocusOnTab: true
                                        border.width: activeFocus ? 2 : 0
                                        border.color: Kirigami.Theme.focusColor
                                        function open() {
                                            if (calendar.showCard) {
                                                eventCard.openFor(block.modelData.ev, calendar.selectedDate, block);
                                            } else {
                                                calendar.editEntry(block.modelData.ev, calendar.selectedDate);
                                            }
                                        }
                                        Keys.onReturnPressed: open()
                                        Keys.onEnterPressed: open()
                                        Keys.onMenuPressed: entryMenu.openFor(block.modelData.ev, calendar.selectedDate)
                                        HoverHandler {
                                            id: blockHover
                                            cursorShape: Qt.PointingHandCursor
                                        }
                                        TapHandler {
                                            onTapped: block.open()
                                        }
                                        PlasmaComponents.ToolTip.text: blockLabel.text
                                        PlasmaComponents.ToolTip.visible: blockHover.hovered && blockLabel.truncated
                                        PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay

                                        PlasmaComponents.Label {
                                            id: blockLabel
                                            anchors.fill: parent
                                            anchors.margins: 3
                                            // Title first: in a narrow block it is what is left to read.
                                            text: block.modelData.ev.title + "  " + calendar.shortTime(block.modelData.ev.startDateTime) + "–" + calendar.shortTime(block.modelData.ev.endDateTime)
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

                                // Now line on today, with the time in the hour column.
                                Item {
                                    id: timelineNow
                                    visible: timeline.isToday
                                    readonly property color tone: calendar.readable(Kirigami.Theme.negativeTextColor, Kirigami.Theme.backgroundColor)
                                    y: (timeline.nowHour - timeline.firstHour) * timeline.hourHeight
                                    width: hoursArea.width
                                    z: 2

                                    Rectangle {
                                        x: 0
                                        y: -height / 2
                                        width: nowTime.implicitWidth + 6
                                        height: nowTime.implicitHeight + 2
                                        radius: Kirigami.Units.cornerRadius
                                        color: timelineNow.tone
                                        PlasmaComponents.Label {
                                            id: nowTime
                                            anchors.centerIn: parent
                                            text: calendar.shortTime(calendar.today)
                                            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                                            font.weight: Font.DemiBold
                                            font.features: { "tnum": 1 }
                                            color: calendar.textOnFill(timelineNow.tone)
                                            textFormat: Text.PlainText
                                        }
                                    }
                                    Rectangle {
                                        x: hoursArea.labelWidth
                                        y: -1
                                        width: hoursArea.width - x
                                        height: 2
                                        color: timelineNow.tone
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // ------------------------------------------------ "now" line (day list)

    // The current time in the time column, then a red rule across the row.
    Component {
        id: nowLineComponent
    RowLayout {
        id: nowLine
        readonly property color tone: calendar.readable(Kirigami.Theme.negativeTextColor, Kirigami.Theme.backgroundColor)
        spacing: Kirigami.Units.mediumSpacing
        Accessible.role: Accessible.Separator
        Accessible.name: i18nc("@info:accessible", "Now, %1", calendar.shortTime(calendar.today))

        PlasmaComponents.Label {
            Layout.preferredWidth: timeMetrics.width + Kirigami.Units.smallSpacing * 2
            horizontalAlignment: Text.AlignRight
            text: calendar.shortTime(calendar.today)
            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
            color: nowLine.tone
            textFormat: Text.PlainText
        }
        Rectangle {
            implicitWidth: 6
            implicitHeight: 6
            radius: 3
            color: nowLine.tone
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: nowLine.tone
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

        // A free line kept for a multi-day bar drawn over the week.
        readonly property bool isSlot: modelData.spanSlot !== undefined
        readonly property bool isOverdueFold: modelData.overdueCount !== undefined
        readonly property int kind: isOverdueFold || isSlot ? 0 : calendar.kindOf(modelData)
        readonly property bool dimmed: !isOverdueFold && !isSlot && calendar.isDimmed(modelData)
        // All-day events and tasks: a translucent fill of the calendar colour.
        readonly property bool filled: isOverdueFold || (!isSlot && (modelData.isAllDay || kind === 2) && !dimmed)
        readonly property color fill: isOverdueFold ? Kirigami.Theme.negativeBackgroundColor
            : Kirigami.ColorUtils.tintWithAlpha(background, modelData.eventColor || Kirigami.Theme.highlightColor, 0.3)

        // Start time (due time of a task) before the title, where the parent asks for it.
        readonly property bool showTime: parent !== null && parent.lineTimes === true && !isSlot && !isOverdueFold
            && kind !== 0 && !modelData.isAllDay && !calendar.isMultiDay(modelData)

        // Recurring meetings recede so one-off entries stand out (setting):
        // a dimmer colour that still reads at 4.5:1.
        readonly property bool muted: calendar.muteRecurring && kind === 1 && !dimmed && !filled && calendar.taskActions.isRecurring(modelData.title, modelData.endDateTime)

        height: kind === 2 ? calendar.taskLineHeight : calendar.lineHeight
        enabled: !isSlot
        opacity: isSlot ? 0 : 1

        Rectangle {
            anchors.fill: parent
            anchors.topMargin: 1
            visible: line.filled
            color: line.fill
            radius: 2
        }

        HoverHandler {
            id: lineHover
            cursorShape: line.isOverdueFold || line.kind !== 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
        }
        // Hover: the line lights up, so it is clear it opens this entry.
        Rectangle {
            anchors.fill: parent
            anchors.topMargin: line.filled ? 1 : 0
            visible: lineHover.hovered && (line.kind !== 0 || line.isOverdueFold)
            color: Kirigami.ColorUtils.tintWithAlpha(line.filled ? line.fill : line.background, Kirigami.Theme.highlightColor, 0.3)
            border.width: 1
            border.color: Kirigami.Theme.highlightColor
            radius: 2
        }
        PlasmaComponents.ToolTip.text: line.isOverdueFold || line.isSlot ? "" : line.modelData.title + (line.modelData.isAllDay ? ""
            : " · " + calendar.shortTime(line.modelData.startDateTime)
              + (line.kind === 2 ? "" : "–" + calendar.shortTime(line.modelData.endDateTime)))
        PlasmaComponents.ToolTip.visible: lineHover.hovered && label.truncated
        PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
        Accessible.role: Accessible.StaticText
        Accessible.ignored: line.isSlot
        Accessible.name: line.isOverdueFold || line.isSlot ? label.text
            : (line.kind === 2 ? i18nc("@info:accessible", "Task") + ": " : "") + line.modelData.title
              + (line.dimmed ? ", " + (line.kind === 2 ? i18nc("@info:accessible", "done") : i18nc("@info:accessible", "cancelled")) : "")

        Row {
            id: lineRow
            anchors.fill: parent
            anchors.topMargin: line.filled ? 1 : 0
            anchors.leftMargin: taskBox.visible ? 0 : 3
            anchors.rightMargin: 2
            spacing: taskBox.visible ? 0 : 3

            Kirigami.Icon {
                visible: line.isOverdueFold
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(calendar.lineHeight * 0.8)
                height: width
                source: "emblem-important-symbolic"
                isMask: true
                color: label.color
            }

            // The checkbox: its own click target (the whole line height, at
            // least 20 px wide), apart from the title, which opens the entry.
            Item {
                id: taskBox
                visible: line.kind === 2
                width: Math.max(20, line.height)
                height: line.height

                Rectangle {
                    anchors.centerIn: parent
                    width: Math.round(line.height * 0.62)
                    height: width
                    radius: 2
                    color: line.dimmed ? label.color
                        : boxArea.containsMouse ? Kirigami.ColorUtils.tintWithAlpha(line.fill, Kirigami.Theme.highlightColor, 0.35) : "transparent"
                    border.width: boxArea.containsMouse ? 2 : 1.5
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
                id: timeLabel
                visible: line.showTime
                anchors.verticalCenter: parent.verticalCenter
                leftPadding: taskBox.visible ? 2 : 0
                text: line.showTime ? calendar.shortTime(line.kind === 2 ? line.modelData.endDateTime : line.modelData.startDateTime) : ""
                font.pixelSize: calendar.monthFontSize
                font.features: { "tnum": 1 }
                color: line.filled ? calendar.dimmedReadable(Kirigami.Theme.textColor, line.fill) : calendar.dimmedReadable(Kirigami.Theme.textColor, line.background)
                textFormat: Text.PlainText
            }

            PlasmaComponents.Label {
                id: label
                anchors.verticalCenter: parent.verticalCenter
                leftPadding: timeLabel.visible && taskBox.visible ? 3 : 0
                width: lineRow.width - (taskBox.visible ? taskBox.width + lineRow.spacing : 0) - (line.isOverdueFold ? calendar.lineHeight * 0.8 + lineRow.spacing : 0)
                    - (timeLabel.visible ? timeLabel.width + lineRow.spacing : 0)
                text: line.isSlot ? "" : line.isOverdueFold ? i18ncp("@label in a day cell", "%1 overdue task", "%1 overdue tasks", line.modelData.overdueCount) : line.modelData.title
                textFormat: Text.PlainText
                font.pixelSize: calendar.monthFontSize
                font.weight: line.filled ? Font.DemiBold : Font.Normal
                font.strikeout: line.dimmed
                color: line.isSlot ? Kirigami.Theme.textColor
                    : line.isOverdueFold ? calendar.readable(Kirigami.Theme.negativeTextColor, line.fill)
                    : line.filled ? calendar.readable(Kirigami.Theme.textColor, line.fill)
                    : line.dimmed ? calendar.dimmedReadable(Kirigami.Theme.textColor, line.background)
                    : line.muted ? calendar.dimmedReadable(line.modelData.eventColor || Kirigami.Theme.textColor, line.background)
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
                // In the "+N more" list: it gives way to the card, which opens
                // next to the day's cell.
                const anchorItem = line.parent && line.parent.lineInPopup === true ? dayMore.anchorItem : line;
                if (anchorItem !== line) {
                    dayMore.close();
                }
                if (line.isOverdueFold) {
                    calendar.selectDay(line.day);
                    calendar.dayView = "list";
                    return;
                }
                // An entry: its card next to it (setting), else the day
                // panel with the entry unfolded.
                if (calendar.showCard) {
                    calendar.selectedDate = line.day;
                    eventCard.openFor(line.modelData, line.day, anchorItem);
                } else {
                    calendar.editEntry(line.modelData, line.day);
                }
            }
        }
    }
    }

    // --------------------------------------------- "+N more": the whole day

    // Every entry of a day laid over its cell: tick tasks or open an entry
    // without leaving the month (round six).
    QQC2.Popup {
        id: dayMore

        property date day: new Date()
        property Item anchorItem: null
        property real anchorY: 0
        readonly property var entries: {
            calendar.eventsRevision;
            const spans = calendar.weekSpans(day);
            return calendar.eventsOf(day).filter(ev => spans.keys[calendar.entryKey(ev)])
                .concat(calendar.cellEntries(day).filter(e => e.spanSlot === undefined));
        }

        function openFor(onDay, item) {
            day = onDay;
            anchorItem = item;
            const p = item.mapToItem(calendar, 0, 0);
            width = Math.max(item.width, Kirigami.Units.gridUnit * 15);
            x = Math.max(Kirigami.Units.smallSpacing, Math.min(calendar.width - width - Kirigami.Units.smallSpacing, p.x));
            anchorY = p.y;
            place();
            open();
        }
        // On the cell's top edge, moved up as far as needed to fit.
        function place() {
            y = Math.max(Kirigami.Units.smallSpacing, Math.min(calendar.height - height - Kirigami.Units.smallSpacing, anchorY));
        }
        onHeightChanged: place()

        parent: calendar
        padding: Kirigami.Units.smallSpacing
        focus: true
        closePolicy: QQC2.Popup.CloseOnEscape | QQC2.Popup.CloseOnPressOutside
        height: Math.min(implicitHeight, calendar.height - Kirigami.Units.smallSpacing * 2)

        background: Rectangle {
            color: Kirigami.Theme.backgroundColor
            radius: Kirigami.Units.cornerRadius
            border.color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.25)
        }

        // A Loader takes its item's implicit size.
        contentItem: Loader {
            sourceComponent: dayMoreList
        }
    }


    Component {
        id: dayMoreList
    Flickable {
            id: moreFlick
            implicitHeight: moreColumn.implicitHeight
            contentHeight: moreColumn.implicitHeight
            contentWidth: width
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: moreColumn
                width: moreFlick.width
                spacing: 1

                readonly property date lineDay: dayMore.day
                readonly property color lineBackground: Kirigami.Theme.backgroundColor
                readonly property real lineWidth: width
                readonly property bool lineTimes: true
                readonly property bool lineInPopup: true

                PlasmaComponents.Label {
                    width: parent.width
                    leftPadding: 3
                    bottomPadding: Kirigami.Units.smallSpacing
                    text: calendar.longDate(dayMore.day, false)
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    Accessible.role: Accessible.Heading
                }
                Repeater {
                    model: dayMore.entries
                    delegate: entryLineComponent
                }
            }
        }
    }

    // Screenshots grab only the popup's content, not its popups: the "+N more"
    // list is drawn here again for the demo state.
    property bool demoMoreShown: false
    Rectangle {
        visible: calendar.demoMoreShown && dayMore.opened
        x: dayMore.x
        y: dayMore.y
        width: dayMore.width
        height: dayMore.height
        z: 50
        color: Kirigami.Theme.backgroundColor
        radius: Kirigami.Units.cornerRadius
        border.color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.25)
        Loader {
            anchors.fill: parent
            anchors.margins: dayMore.padding
            active: parent.visible
            sourceComponent: dayMoreList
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
            onTriggered: calendar.editEntry(entryMenu.entry, entryMenu.day, true)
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
            onTriggered: calendar.moveTaskTo(entryMenu.entry, calendar.addDays(calendar.today, 1))
        }
        MenuEntry {
            visible: entryMenu.isTask && !entryMenu.recurring && entryMenu.overdue
            text: i18nc("@action:inmenu", "Move to today")
            icon.name: "go-jump-today"
            onTriggered: calendar.moveTaskTo(entryMenu.entry, calendar.startOfDay(calendar.today))
        }
        MenuEntry {
            visible: entryMenu.isTask && !entryMenu.recurring && entryMenu.overdue
            text: i18nc("@action:inmenu", "Move to tomorrow")
            icon.name: "go-next"
            onTriggered: calendar.moveTaskTo(entryMenu.entry, calendar.addDays(calendar.today, 1))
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
        onAccepted: calendar.moveTaskTo(entry, calendar.startOfDay(value))
    }

    // ------------------------------------------------- undo / message bar

    Rectangle {
        id: messageBar

        property bool withUndo: false
        property var retry: null
        property alias text: messageLabel.text

        function show(message, undo, retryAction) {
            text = message;
            withUndo = undo;
            retry = retryAction || null;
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
            PlasmaComponents.Button {
                visible: messageBar.retry !== null
                text: i18nc("@action:button", "Retry")
                icon.name: "view-refresh"
                onClicked: {
                    const again = messageBar.retry;
                    messageBar.hide();
                    calendar.act(again);
                }
            }
        }
    }
}
