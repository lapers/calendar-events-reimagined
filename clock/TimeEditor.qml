/*
    SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Date, start and end time (or the due time of a task) and "All day", with
// Done and Cancel. Used by the unfolded row (EntryDetails) and by the card,
// where the time is changed in place (round six). It only collects the
// values: accepted(value) hands { start, end, allDay } to the caller.

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2

import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.dateandtime as DateAndTime

Flow {
    id: editor

    // The CalendarView (helpers) and the entry being changed.
    required property var view
    required property var entry

    readonly property bool isTask: view.kindOf(entry) === 2
    property date editStart: isTask ? entry.endDateTime : entry.startDateTime
    property date editEnd: entry.endDateTime
    property bool editAllDay: entry.isAllDay

    signal accepted(var value)
    signal cancelled()

    function finish() {
        accepted({ start: editStart, end: editEnd, allDay: editAllDay });
    }
    function setEditDate(d) {
        const length = editEnd - editStart;
        editStart = new Date(d.getFullYear(), d.getMonth(), d.getDate(), editStart.getHours(), editStart.getMinutes());
        editEnd = new Date(editStart.getTime() + length);
    }
    function setEditStart(h, m) {
        const length = editEnd - editStart;
        editStart = new Date(editStart.getFullYear(), editStart.getMonth(), editStart.getDate(), h, m);
        editEnd = new Date(editStart.getTime() + length);
    }
    function setEditEnd(h, m) {
        editEnd = new Date(editStart.getFullYear(), editStart.getMonth(), editStart.getDate(), h, m);
    }
    // The first field takes the focus, so the keys work at once.
    function focusFirst() {
        (editAllDay ? dateButton : startHour).forceActiveFocus();
    }

    spacing: Kirigami.Units.smallSpacing
    Keys.onReturnPressed: finish()
    Keys.onEnterPressed: finish()
    Keys.onEscapePressed: cancelled()

    PlasmaComponents.Button {
        id: dateButton
        icon.name: "view-calendar-day"
        text: editor.view.formatShortDate(editor.editStart)
        Accessible.name: i18nc("@action:button", "Date: %1", text)
        onClicked: datePopupLoader.active = true
    }
    // Start (or due) time: hour and minute stay together when the line wraps.
    Row {
        visible: !editor.editAllDay
        spacing: Kirigami.Units.smallSpacing
        PlasmaComponents.SpinBox {
            id: startHour
            visible: !editor.editAllDay
            from: 0; to: 23
            value: editor.editStart.getHours()
            Accessible.name: editor.isTask ? i18nc("@label:spinbox", "Due hour") : i18nc("@label:spinbox", "Start hour")
            onValueModified: editor.setEditStart(value, editor.editStart.getMinutes())
        }
        PlasmaComponents.SpinBox {
            visible: !editor.editAllDay
            from: 0; to: 59; stepSize: 5
            value: editor.editStart.getMinutes()
            textFromValue: (v, locale) => String(v).padStart(2, "0")
            Accessible.name: editor.isTask ? i18nc("@label:spinbox", "Due minute") : i18nc("@label:spinbox", "Start minute")
            onValueModified: editor.setEditStart(editor.editStart.getHours(), value)
        }
    }
    // End time.
    Row {
        visible: !editor.editAllDay && !editor.isTask
        spacing: Kirigami.Units.smallSpacing
        PlasmaComponents.Label {
            visible: !editor.editAllDay && !editor.isTask
            height: startHour.height
            verticalAlignment: Text.AlignVCenter
            text: "–"
        }
        PlasmaComponents.SpinBox {
            visible: !editor.editAllDay && !editor.isTask
            from: 0; to: 23
            value: editor.editEnd.getHours()
            Accessible.name: i18nc("@label:spinbox", "End hour")
            onValueModified: editor.setEditEnd(value, editor.editEnd.getMinutes())
        }
        PlasmaComponents.SpinBox {
            visible: !editor.editAllDay && !editor.isTask
            from: 0; to: 59; stepSize: 5
            value: editor.editEnd.getMinutes()
            textFromValue: (v, locale) => String(v).padStart(2, "0")
            Accessible.name: i18nc("@label:spinbox", "End minute")
            onValueModified: editor.setEditEnd(editor.editEnd.getHours(), value)
        }
    }
    PlasmaComponents.CheckBox {
        height: startHour.height
        text: i18nc("@option:check", "All day")
        checked: editor.editAllDay
        onToggled: editor.editAllDay = checked
    }
    Row {
        spacing: Kirigami.Units.smallSpacing
        PlasmaComponents.Button {
            text: i18nc("@action:button", "Done")
            icon.name: "dialog-ok-apply"
            onClicked: editor.finish()
        }
        PlasmaComponents.ToolButton {
            text: i18nc("@action:button", "Cancel")
            onClicked: editor.cancelled()
        }
    }

    // The date picker is created on first use.
    Loader {
        id: datePopupLoader
        active: false
        sourceComponent: DateAndTime.DatePopup {
            value: editor.editStart
            Component.onCompleted: open()
            onAccepted: editor.setEditDate(value)
            onClosed: Qt.callLater(() => datePopupLoader.active = false)
        }
    }
}
