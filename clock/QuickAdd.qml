/*
    SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Quick add at the top of the day panel: type a title with an optional time
// ("Lunch 13:00", "Call 9am tomorrow"), pick Event or Task, Enter saves it
// on the selected day in the last calendar used. The field's placeholder is
// an example; while typing, the end of the field says what Enter will do
// (round six: below the field it was always cut off on a narrow panel).
// The calendar picker has the whole second line. More… opens Merkuro.

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2

import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: quick

    // The CalendarView (helpers, taskActions, act()).
    required property var view

    // 1 event, 2 task.
    property int kind: 1
    readonly property var parsed: field.text.trim() === "" || !view.taskActions ? null : view.taskActions.parseQuickAdd(field.text, view.selectedDate)
    // Calendars that take this kind of entry. Read again when the popup opens
    // and when the kind changes: the list arrives after the popup is built.
    property var calendars: []
    function refreshCalendars() {
        calendars = view.taskActions ? view.taskActions.calendars(kind) : [];
    }
    onKindChanged: refreshCalendars()
    onVisibleChanged: if (visible) refreshCalendars()
    Component.onCompleted: refreshCalendars()
    Connections {
        target: root
        function onExpandedChanged() {
            if (root.expanded) {
                quick.refreshCalendars();
            }
        }
    }

    spacing: 2

    function focusField() {
        field.forceActiveFocus();
    }

    // What Enter will do: "17 Dec, 1:00 PM", "all day 17 Dec", "due 17 Dec".
    readonly property string outcome: {
        if (!parsed) {
            return "";
        }
        if (parsed.title === "") {
            return i18nc("@info", "Type a title too");
        }
        const day = view.formatShortDate(parsed.date);
        return parsed.hasTime ? i18nc("@info %1 date, %2 time", "→ %1, %2", day, view.shortTime(parsed.start))
            : kind === 2 ? i18nc("@info %1 date", "→ due %1", day)
            : i18nc("@info %1 date", "→ all day %1", day);
    }

    function submit() {
        if (!parsed || parsed.title === "" || calendarCombo.currentValue === undefined) {
            return;
        }
        const kindNow = kind, title = parsed.title, start = parsed.start, hasTime = parsed.hasTime, calendarId = calendarCombo.currentValue;
        view.act(() => view.taskActions.create(kindNow, title, start, hasTime, calendarId));
        field.clear();
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        PlasmaComponents.TextField {
            id: field
            Layout.fillWidth: true
            // The outcome sits at the end of the field while there is room for
            // it; with a long text it gives way to a tooltip under the field.
            readonly property bool outcomeFits: quick.outcome !== ""
                && contentWidth + outcomeLabel.implicitWidth + Kirigami.Units.largeSpacing * 2 < width - leftPadding
            rightPadding: (outcomeFits ? outcomeLabel.implicitWidth + Kirigami.Units.largeSpacing : 0) + Kirigami.Units.smallSpacing * 2
            placeholderText: quick.kind === 2 ? i18nc("@info:placeholder an example", "Add a task: “Pay rent Friday”…")
                : i18nc("@info:placeholder an example", "Add: “Lunch 13:00”…")
            Accessible.name: i18nc("@label:textbox", "New entry on %1", quick.view.selectedDate.toLocaleDateString(Qt.locale(), Locale.LongFormat))
            Accessible.description: quick.outcome
            onAccepted: quick.submit()
            onActiveFocusChanged: if (activeFocus && quick.calendars.length === 0) quick.refreshCalendars()
            Keys.onEscapePressed: event => {
                if (text !== "") {
                    clear();
                    event.accepted = true;
                } else {
                    event.accepted = false;
                }
            }
            // Ctrl+Enter adds a task whatever kind is chosen.
            Keys.onPressed: event => {
                if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && (event.modifiers & Qt.ControlModifier)) {
                    quick.kind = 2;
                    quick.submit();
                    event.accepted = true;
                }
            }

            PlasmaComponents.Label {
                id: outcomeLabel
                anchors.right: parent.right
                anchors.rightMargin: Kirigami.Units.smallSpacing * 2
                anchors.verticalCenter: parent.verticalCenter
                visible: field.outcomeFits
                text: quick.outcome
                font: Kirigami.Theme.smallFont
                color: quick.parsed && quick.parsed.title !== "" ? quick.view.readable(Kirigami.Theme.highlightColor, Kirigami.Theme.backgroundColor) : quick.view.mutedTextColor
                textFormat: Text.PlainText
            }
            PlasmaComponents.ToolTip.text: quick.outcome
            PlasmaComponents.ToolTip.visible: activeFocus && quick.outcome !== "" && !outcomeFits
            PlasmaComponents.ToolTip.delay: 0
        }

        QQC2.ButtonGroup {
            id: kindGroup
        }
        Row {
            PlasmaComponents.Button {
                text: i18nc("@option:radio kind of new entry", "Event")
                checkable: true
                checked: quick.kind === 1
                QQC2.ButtonGroup.group: kindGroup
                onClicked: quick.kind = 1
            }
            PlasmaComponents.Button {
                text: i18nc("@option:radio kind of new entry", "Task")
                checkable: true
                checked: quick.kind === 2
                QQC2.ButtonGroup.group: kindGroup
                onClicked: quick.kind = 2
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        PlasmaComponents.ComboBox {
            id: calendarCombo
            Layout.fillWidth: true
            model: quick.calendars
            textRole: "name"
            valueRole: "id"
            Accessible.name: i18nc("@label:listbox", "Calendar for the new entry")
            function pickDefault() {
                if (quick.view.taskActions) {
                    currentIndex = Math.max(0, indexOfValue(quick.view.taskActions.lastCalendar(quick.kind)));
                }
            }
            onModelChanged: pickDefault()
            Component.onCompleted: pickDefault()
            Connections {
                target: quick.view.taskActions
                function onCreated() {
                    calendarCombo.pickDefault();
                }
            }
        }

        PlasmaComponents.ToolButton {
            icon.name: "org.kde.merkuro.calendar"
            display: QQC2.AbstractButton.IconOnly
            text: i18nc("@action:button", "More… (open Merkuro)")
            onClicked: quick.view.taskActions.openInMerkuro()
            PlasmaComponents.ToolTip.text: text
            PlasmaComponents.ToolTip.visible: hovered
        }
    }
}
