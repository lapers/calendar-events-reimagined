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
    // "Edit…" opened it: the title starts in edit mode.
    property bool startEditing: false

    property var info: null
    // "occurrence" or "all", asked once per unfolding of a recurring entry.
    property string scope: ""
    property var pending: null
    // Which value is being edited: "", "title", "times", "location", "description".
    property string editing: ""

    readonly property bool isTask: view.kindOf(entry) === 2
    readonly property bool recurring: info !== null && info.recurring === true

    spacing: Kirigami.Units.smallSpacing

    Component.onCompleted: {
        view.taskActions.requestDetails(entry.title, entry.endDateTime);
        if (startEditing) {
            editing = "title";
            view.editRequested = false;
        }
    }

    // Editable values light up under the pointer, so it is clear a click changes them.
    component EditableBackground: Rectangle {
        required property bool hovered
        radius: Kirigami.Units.cornerRadius
        color: hovered ? Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.highlightColor, 0.18) : "transparent"
        border.color: hovered ? Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.highlightColor, 0.5) : "transparent"
    }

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
            // The safer choice is first and has the focus: Enter changes only this one.
            PlasmaComponents.Button {
                id: occurrenceButton
                text: i18nc("@action:button %1 is a date", "Only %1", details.view.formatShortDate(details.entry.startDateTime))
                onClicked: details.chooseScope("occurrence")
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                Connections {
                    target: details
                    function onPendingChanged() {
                        if (details.pending !== null) {
                            occurrenceButton.forceActiveFocus();
                        }
                    }
                }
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
        leftPadding: 3
        rightPadding: 3
        background: EditableBackground {
            hovered: whenArea.containsMouse
        }
        PlasmaComponents.ToolTip.text: i18nc("@info:tooltip", "Click to change. Saved when you leave the field; Esc cancels.")
        PlasmaComponents.ToolTip.visible: whenArea.containsMouse
        PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay * 2
        MouseArea {
            id: whenArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: details.beginTimes()
        }
    }
    // The time editor is built only while it is open (it is heavy).
    function beginTimes() {
        editing = "times";
    }

    Loader {
        Layout.fillWidth: true
        active: details.editing === "times"
        visible: active
        sourceComponent: TimeEditor {
            view: details.view
            entry: details.entry
            Component.onCompleted: focusFirst()
            onAccepted: value => {
                details.editing = "";
                details.commit("times", value);
            }
            onCancelled: details.editing = ""
        }
    }

    // ---- meeting link
    RowLayout {
        visible: details.info !== null && details.info.joinUrl !== ""
        spacing: Kirigami.Units.largeSpacing

        JoinButton {
            service: details.info ? details.info.joinService : ""
            url: details.info ? details.info.joinUrl : ""
            primary: details.view.startsIn(details.entry).ended !== true
        }
        PlasmaComponents.Label {
            readonly property var countdown: details.view.startsIn(details.entry)
            text: countdown.text
            color: countdown.urgent ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
            textFormat: Text.PlainText
        }
        PlasmaComponents.ToolButton {
            visible: details.info !== null && !!details.info.phoneUrl
            text: i18nc("@action:button", "By phone")
            icon.name: "call-start-symbolic"
            onClicked: Qt.openUrlExternally(details.info.phoneUrl)
            PlasmaComponents.ToolTip.text: i18nc("@info:tooltip", "Phone numbers and PIN to join by phone")
            PlasmaComponents.ToolTip.visible: hovered
            PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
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
            text: empty ? i18nc("@action:button", "Add a place") : details.info.locationHtml
            color: empty ? details.view.mutedTextColor : Kirigami.Theme.textColor
            wrapMode: Text.Wrap
            textFormat: empty ? Text.PlainText : Text.StyledText
            Accessible.role: Accessible.Button
            leftPadding: 3
            rightPadding: 3
            background: EditableBackground {
                hovered: placeArea.containsMouse && !parent.hoveredLink
            }
            MouseArea {
                id: placeArea
                anchors.fill: parent
                hoverEnabled: true
                // Links stay clickable; elsewhere a click edits the place.
                cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.IBeamCursor
                onClicked: mouse => {
                    const link = parent.linkAt(mouse.x, mouse.y);
                    if (link) {
                        Qt.openUrlExternally(link);
                    } else {
                        details.editing = "location";
                    }
                }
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
        readonly property bool empty: details.info === null || details.info.descriptionHtml === ""
        text: empty ? i18nc("@action:button", "Add a description") : details.info.descriptionHtml
        textFormat: Text.StyledText
        color: empty ? details.view.mutedTextColor : Kirigami.Theme.textColor
        wrapMode: Text.Wrap
        onLinkActivated: link => Qt.openUrlExternally(link)
        leftPadding: 3
        rightPadding: 3
        background: EditableBackground {
            hovered: descriptionArea.containsMouse && !parent.hoveredLink
        }
        MouseArea {
            id: descriptionArea
            anchors.fill: parent
            hoverEnabled: true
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
            text = details.info ? details.info.descriptionEdit : "";
            forceActiveFocus();
        }
        onActiveFocusChanged: if (!activeFocus && details.editing === "description") {
            details.editing = "";
            if (details.info && text !== details.info.descriptionEdit) {
                details.commit("description", text);
            }
        }
    }

    // ---- the entry's own link and attachments
    EntryLinks {
        Layout.fillWidth: true
        info: details.info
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
            color: details.view.mutedTextColor
        }
        AttendeeChips {
            Layout.fillWidth: true
            view: details.view
            attendees: details.info ? details.info.attendees : []
            organizerEmail: details.info && details.info.organizerEmail ? details.info.organizerEmail : ""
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
            // Found in the list itself (indexOfValue() is not ready while the
            // combo is built, which left it empty); unknown: says so.
            currentIndex: {
                const id = details.info ? details.info.calendarId : 0;
                for (let i = 0; i < model.length; ++i) {
                    if (model[i].id == id) {
                        return i;
                    }
                }
                return -1;
            }
            displayText: currentIndex < 0 ? i18nc("@item:inlistbox no calendar chosen", "Calendar…") : currentText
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
}
