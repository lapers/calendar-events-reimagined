/*
    SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// An entry of the day list, unfolded: its details, each editable where it
// is shown. Click a value to change it; it is saved when you leave the
// field (Enter, a click elsewhere) and can be undone from the bar. For a
// recurring entry the first change asks: only this occurrence, or all.

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2

import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.dateandtime as DateAndTime

ColumnLayout {
    id: details

    required property var view
    required property var entry
    required property date day

    property var info: null
    // "occurrence" or "all", asked once per unfolding of a recurring entry.
    property string scope: ""
    property var pending: null
    // Which value is being edited: "", "title", "times", "location", "description".
    property string editing: ""

    readonly property bool isTask: view.kindOf(entry) === 2
    readonly property bool recurring: info !== null && info.recurring === true

    spacing: Kirigami.Units.smallSpacing

    Component.onCompleted: view.taskActions.requestDetails(entry.title, entry.endDateTime)

    Connections {
        target: details.view.taskActions
        function onDetailsReady(title: string, endMs: real, d: var) {
            if (title === details.entry.title && endMs === details.entry.endDateTime.getTime()) {
                details.info = d;
            }
        }
    }

    function commit(field, value) {
        if (recurring && scope === "") {
            pending = { field: field, value: value };
            return;
        }
        view.saveField(entry, field, value, scope === "" ? "all" : scope);
    }

    function chooseScope(chosen) {
        scope = chosen;
        if (pending) {
            const change = pending;
            pending = null;
            commit(change.field, change.value);
        }
    }

    Keys.onEscapePressed: event => {
        if (editing !== "") {
            editing = "";
            event.accepted = true;
        }
    }

    // ---- recurring: this occurrence or all
    Rectangle {
        Layout.fillWidth: true
        visible: details.pending !== null
        implicitHeight: scopeRow.implicitHeight + Kirigami.Units.largeSpacing
        radius: Kirigami.Units.cornerRadius
        color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.highlightColor, 0.2)
        border.color: Kirigami.Theme.highlightColor

        Flow {
            id: scopeRow
            anchors.fill: parent
            anchors.margins: Kirigami.Units.smallSpacing
            spacing: Kirigami.Units.smallSpacing

            PlasmaComponents.Label {
                text: i18nc("@info", "This repeats. Change:")
                font.weight: Font.DemiBold
                height: occurrenceButton.height
                verticalAlignment: Text.AlignVCenter
            }
            PlasmaComponents.Button {
                id: occurrenceButton
                text: i18nc("@action:button", "Only this one")
                onClicked: details.chooseScope("occurrence")
            }
            PlasmaComponents.Button {
                text: i18nc("@action:button", "All of them")
                onClicked: details.chooseScope("all")
            }
            PlasmaComponents.ToolButton {
                text: i18nc("@action:button", "Cancel")
                onClicked: details.pending = null
            }
        }
    }

    // ---- title (shown in the row above; "Rename" below edits it here)
    PlasmaComponents.TextField {
        id: titleField
        Layout.fillWidth: true
        visible: details.editing === "title"
        Accessible.name: i18nc("@label:textbox", "Title")
        onVisibleChanged: if (visible) {
            text = details.entry.title;
            forceActiveFocus();
            selectAll();
        }
        function finish() {
            if (details.editing !== "title") {
                return;
            }
            details.editing = "";
            if (text.trim() !== "" && text !== details.entry.title) {
                details.commit("title", text);
            }
        }
        onAccepted: finish()
        onActiveFocusChanged: if (!activeFocus) finish()
    }

    // ---- when
    PlasmaComponents.Label {
        Layout.fillWidth: true
        visible: details.editing !== "times"
        text: details.view.whenText(details.entry, details.day) + (details.recurring ? "  ↻ " + details.info.repeat : "")
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        Accessible.role: Accessible.Button
        Accessible.name: i18nc("@action:button", "Change time: %1", text)
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: details.beginTimes()
        }
    }
    // The time editor is built only while it is open (it is heavy).
    property date editStart
    property date editEnd
    property bool editAllDay

    function beginTimes() {
        editStart = isTask ? entry.endDateTime : entry.startDateTime;
        editEnd = entry.endDateTime;
        editAllDay = entry.isAllDay;
        editing = "times";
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
    function finishTimes() {
        editing = "";
        commit("times", { start: editStart, end: editEnd, allDay: editAllDay });
    }

    Loader {
        Layout.fillWidth: true
        active: details.editing === "times"
        visible: active
        sourceComponent: Flow {
            spacing: Kirigami.Units.smallSpacing

            PlasmaComponents.Button {
                icon.name: "view-calendar-day"
                text: details.editStart.toLocaleDateString(Qt.locale(), Locale.ShortFormat)
                onClicked: datePopupLoader.active = true
            }
            PlasmaComponents.SpinBox {
                visible: !details.editAllDay
                from: 0; to: 23
                value: details.editStart.getHours()
                Accessible.name: i18nc("@label:spinbox", "Start hour")
                onValueModified: details.setEditStart(value, details.editStart.getMinutes())
            }
            PlasmaComponents.SpinBox {
                visible: !details.editAllDay
                from: 0; to: 59; stepSize: 5
                value: details.editStart.getMinutes()
                textFromValue: (v, locale) => String(v).padStart(2, "0")
                Accessible.name: i18nc("@label:spinbox", "Start minute")
                onValueModified: details.setEditStart(details.editStart.getHours(), value)
            }
            PlasmaComponents.Label {
                visible: !details.editAllDay && !details.isTask
                text: "–"
            }
            PlasmaComponents.SpinBox {
                visible: !details.editAllDay && !details.isTask
                from: 0; to: 23
                value: details.editEnd.getHours()
                Accessible.name: i18nc("@label:spinbox", "End hour")
                onValueModified: details.setEditEnd(value, details.editEnd.getMinutes())
            }
            PlasmaComponents.SpinBox {
                visible: !details.editAllDay && !details.isTask
                from: 0; to: 59; stepSize: 5
                value: details.editEnd.getMinutes()
                textFromValue: (v, locale) => String(v).padStart(2, "0")
                Accessible.name: i18nc("@label:spinbox", "End minute")
                onValueModified: details.setEditEnd(details.editEnd.getHours(), value)
            }
            PlasmaComponents.CheckBox {
                text: i18nc("@option:check", "All day")
                checked: details.editAllDay
                onToggled: details.editAllDay = checked
            }
            PlasmaComponents.Button {
                text: i18nc("@action:button", "Done")
                icon.name: "dialog-ok-apply"
                onClicked: details.finishTimes()
            }
            PlasmaComponents.ToolButton {
                text: i18nc("@action:button", "Cancel")
                onClicked: details.editing = ""
            }
        }
    }

    // The date picker is created on first use.
    Loader {
        id: datePopupLoader
        active: false
        sourceComponent: DateAndTime.DatePopup {
            value: details.editStart
            Component.onCompleted: open()
            onAccepted: details.setEditDate(value)
            onClosed: Qt.callLater(() => datePopupLoader.active = false)
        }
    }

    // ---- meeting link
    RowLayout {
        visible: details.info !== null && details.info.joinUrl !== ""
        spacing: Kirigami.Units.largeSpacing

        PlasmaComponents.Button {
            icon.name: "call-start"
            text: details.info ? i18nc("@action:button %1 is a service like Microsoft Teams", "Join %1", details.info.joinService) : ""
            highlighted: true
            onClicked: Qt.openUrlExternally(details.info.joinUrl)
        }
        PlasmaComponents.Label {
            readonly property var countdown: details.view.startsIn(details.entry)
            text: countdown.text
            color: countdown.urgent ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
            textFormat: Text.PlainText
        }
    }

    // ---- place
    RowLayout {
        Layout.fillWidth: true
        visible: details.info !== null && details.editing !== "location"
        spacing: Kirigami.Units.smallSpacing

        Kirigami.Icon {
            source: "mark-location"
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: implicitWidth
        }
        PlasmaComponents.Label {
            Layout.fillWidth: true
            readonly property bool empty: details.info === null || details.info.location === ""
            text: empty ? i18nc("@action:button", "Add a place") : details.info.location
            opacity: empty ? 0.6 : 1
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            Accessible.role: Accessible.Button
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.IBeamCursor
                onClicked: details.editing = "location"
            }
        }
    }
    PlasmaComponents.TextField {
        Layout.fillWidth: true
        visible: details.editing === "location"
        placeholderText: i18nc("@info:placeholder", "Address or link")
        Accessible.name: i18nc("@label:textbox", "Place")
        onVisibleChanged: if (visible) {
            text = details.info ? details.info.location : "";
            forceActiveFocus();
        }
        function finish() {
            if (details.editing !== "location") {
                return;
            }
            details.editing = "";
            if (details.info && text !== details.info.location) {
                details.commit("location", text);
            }
        }
        onAccepted: finish()
        onActiveFocusChanged: if (!activeFocus) finish()
    }

    // ---- description
    PlasmaComponents.Label {
        Layout.fillWidth: true
        visible: details.info !== null && details.editing !== "description"
        readonly property bool empty: details.info === null || details.info.description === ""
        text: empty ? i18nc("@action:button", "Add a description") : details.view.linkify(details.info.description)
        textFormat: Text.StyledText
        opacity: empty ? 0.6 : 0.9
        wrapMode: Text.Wrap
        maximumLineCount: 8
        elide: Text.ElideRight
        onLinkActivated: link => Qt.openUrlExternally(link)
        MouseArea {
            anchors.fill: parent
            // Links stay clickable; elsewhere a click edits the text.
            cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.IBeamCursor
            onClicked: mouse => {
                const link = parent.linkAt(mouse.x, mouse.y);
                if (link) {
                    Qt.openUrlExternally(link);
                } else {
                    details.editing = "description";
                }
            }
        }
    }
    PlasmaComponents.TextArea {
        Layout.fillWidth: true
        Layout.preferredHeight: Kirigami.Units.gridUnit * 6
        visible: details.editing === "description"
        wrapMode: TextEdit.Wrap
        Accessible.name: i18nc("@label:textbox", "Description")
        onVisibleChanged: if (visible) {
            text = details.info ? details.info.description : "";
            forceActiveFocus();
        }
        onActiveFocusChanged: if (!activeFocus && details.editing === "description") {
            details.editing = "";
            if (details.info && text !== details.info.description) {
                details.commit("description", text);
            }
        }
    }

    // ---- people (read-only: changing them sends invitations)
    ColumnLayout {
        Layout.fillWidth: true
        visible: details.info !== null && details.info.attendees.length > 0
        spacing: 2

        readonly property var counts: {
            const c = { accepted: 0, tentative: 0, other: 0 };
            for (const a of (details.info ? details.info.attendees : [])) {
                if (a.status === "accepted") c.accepted++;
                else if (a.status === "tentative") c.tentative++;
                else c.other++;
            }
            return c;
        }
        readonly property int total: details.info ? details.info.attendees.length : 0

        PlasmaComponents.Label {
            text: i18nc("@info", "%1 of %2 accepted · %3 maybe", parent.counts.accepted, parent.total, parent.counts.tentative)
            font: Kirigami.Theme.smallFont
            opacity: 0.8
        }
        // Answers at a glance: accepted, maybe, no answer or declined.
        Row {
            Layout.fillWidth: true
            height: Math.round(Kirigami.Units.smallSpacing * 1.5)
            Repeater {
                model: ["accepted", "tentative", "other"]
                Rectangle {
                    required property string modelData
                    width: parent.parent.total > 0 ? parent.width * parent.parent.counts[modelData] / parent.parent.total : 0
                    height: parent.height
                    color: details.view.answerColor(modelData === "other" ? "none" : modelData)
                }
            }
        }
        PlasmaComponents.Label {
            Layout.fillWidth: true
            text: details.info ? details.info.attendees.map(a => a.name).join(", ") : ""
            font: Kirigami.Theme.smallFont
            wrapMode: Text.Wrap
            opacity: 0.8
            textFormat: Text.PlainText
        }
    }

    // ---- reminders
    Flow {
        Layout.fillWidth: true
        visible: details.info !== null
        spacing: Kirigami.Units.smallSpacing

        Kirigami.Icon {
            source: "notifications"
            width: Kirigami.Units.iconSizes.small
            height: width
        }
        Repeater {
            model: details.info ? details.info.reminderMinutes : []
            PlasmaComponents.ToolButton {
                required property int modelData
                text: details.view.reminderText(modelData) + "  ×"
                Accessible.name: i18nc("@action:button", "Remove reminder %1", details.view.reminderText(modelData))
                onClicked: details.commit("reminders", details.info.reminderMinutes.filter(m => m !== modelData))
            }
        }
        PlasmaComponents.ToolButton {
            id: addReminderButton
            text: i18nc("@action:button", "Add reminder")
            icon.name: "list-add"
            onClicked: reminderMenuLoader.active = true
        }
        Loader {
            id: reminderMenuLoader
            active: false
            sourceComponent: PlasmaComponents.Menu {
                Component.onCompleted: popup(addReminderButton, 0, addReminderButton.height)
                onClosed: Qt.callLater(() => reminderMenuLoader.active = false)
                Repeater {
                    model: [0, 10, 30, 60, 1440]
                    PlasmaComponents.MenuItem {
                        required property int modelData
                        text: details.view.reminderText(modelData)
                        enabled: details.info !== null && !details.info.reminderMinutes.includes(modelData)
                        onTriggered: details.commit("reminders", details.info.reminderMinutes.concat([modelData]))
                    }
                }
            }
        }
    }

    // ---- calendar and priority
    RowLayout {
        Layout.fillWidth: true
        visible: details.info !== null
        spacing: Kirigami.Units.smallSpacing

        PlasmaComponents.ComboBox {
            id: calendarCombo
            Layout.fillWidth: true
            visible: count > 0
            textRole: "name"
            valueRole: "id"
            Accessible.name: i18nc("@label:listbox", "Calendar")
            model: details.view.taskActions.calendars(details.isTask ? 2 : 1)
            Connections {
                target: details
                function onInfoChanged() {
                    if (details.info) {
                        calendarCombo.currentIndex = calendarCombo.indexOfValue(details.info.calendarId);
                    }
                }
            }
            onActivated: details.view.taskActions.moveToCalendar(details.entry.title, details.entry.endDateTime, currentValue)
        }
        PlasmaComponents.ComboBox {
            visible: details.isTask
            textRole: "text"
            valueRole: "value"
            Accessible.name: i18nc("@label:listbox", "Priority")
            model: [
                { text: i18nc("@item:inlistbox priority", "No priority"), value: 0 },
                { text: i18nc("@item:inlistbox priority", "High"), value: 1 },
                { text: i18nc("@item:inlistbox priority", "Medium"), value: 5 },
                { text: i18nc("@item:inlistbox priority", "Low"), value: 9 },
            ]
            currentIndex: {
                const p = details.info ? details.info.priority : 0;
                return p === 0 ? 0 : p <= 3 ? 1 : p <= 6 ? 2 : 3;
            }
            onActivated: details.commit("priority", currentValue)
        }
    }

    Flow {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        PlasmaComponents.ToolButton {
            text: i18nc("@action:button", "Rename")
            icon.name: "edit-rename"
            onClicked: details.editing = "title"
        }
        PlasmaComponents.ToolButton {
            text: i18nc("@action:button", "Open in Merkuro")
            icon.name: "org.kde.merkuro.calendar"
            onClicked: details.view.taskActions.openInMerkuro()
        }
    }

    PlasmaComponents.Label {
        Layout.fillWidth: true
        text: i18nc("@info", "Click a value to change it. It is saved when you leave the field.")
        font: Kirigami.Theme.smallFont
        opacity: 0.6
        wrapMode: Text.Wrap
    }
}
