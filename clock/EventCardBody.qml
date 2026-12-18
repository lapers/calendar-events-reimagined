/*
    SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// What the EventCard shows: header in the calendar colour, repeat rule,
// meeting link, place, description, people, reminders and actions.

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2

import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami

ColumnLayout {
id: body

// The EventCard (or, for screenshots, anything with the same properties).
required property var card

    // The time is changed right here (round six): a click on it in the header
    // opens the editor; a recurring entry then asks "only this one / all".
    property bool editingTime: false
    property var pendingTimes: null
    readonly property bool canEditTime: card.entry !== null && card.view.taskActions !== null && card.view.kindOf(card.entry) !== 0
    Connections {
        target: body.card
        function onEntryChanged() {
            body.editingTime = false;
            body.pendingTimes = null;
        }
    }
    function saveTimes(value, scope) {
        const ev = card.entry;
        card.view.act(() => card.view.taskActions.updateField(ev.title, ev.endDateTime, ev.startDateTime, "times", value, scope));
        editingTime = false;
        pendingTimes = null;
        card.close();
    }

    spacing: 0

    // Header in the colour of the calendar.
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: headerColumn.implicitHeight + Kirigami.Units.largeSpacing * 2
        color: body.card.headerColor
        radius: Kirigami.Units.cornerRadius

        ColumnLayout {
            id: headerColumn
            anchors.fill: parent
            anchors.margins: Kirigami.Units.largeSpacing
            spacing: 2

            PlasmaComponents.Label {
                Layout.fillWidth: true
                // A title with a link in it gets the link clickable.
                readonly property bool linked: body.card.details !== null && body.card.details.titleHtml !== undefined && body.card.details.titleHtml !== ""
                text: linked ? body.card.details.titleHtml : body.card.entry ? body.card.entry.title : ""
                font.pixelSize: Kirigami.Theme.defaultFont.pixelSize * 1.2
                font.weight: Font.DemiBold
                font.strikeout: body.card.entry !== null && body.card.view.isDimmed(body.card.entry)
                color: body.card.view.textOnFill(body.card.headerColor)
                linkColor: color
                wrapMode: Text.Wrap
                textFormat: linked ? Text.StyledText : Text.PlainText
                onLinkActivated: link => Qt.openUrlExternally(link)
                HoverHandler {
                    cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor
                }
            }
            // When: a click changes the time on the card.
            PlasmaComponents.Label {
                id: whenLabel
                Layout.fillWidth: true
                text: (body.card.entry ? body.card.view.whenText(body.card.entry, body.card.day) : "") + (body.canEditTime ? "  ✎" : "")
                color: body.card.view.textOnFill(body.card.headerColor)
                font.underline: body.canEditTime && (whenArea.containsMouse || whenArea.activeFocus)
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                Accessible.role: body.canEditTime ? Accessible.Button : Accessible.StaticText
                Accessible.name: body.canEditTime ? i18nc("@action:button", "Change time: %1", text) : text
                MouseArea {
                    id: whenArea
                    anchors.fill: parent
                    enabled: body.canEditTime
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    activeFocusOnTab: body.canEditTime
                    onClicked: body.editingTime = !body.editingTime
                    Keys.onSpacePressed: body.editingTime = !body.editingTime
                    Keys.onReturnPressed: body.editingTime = !body.editingTime
                }
                PlasmaComponents.ToolTip.text: i18nc("@info:tooltip", "Change the time")
                PlasmaComponents.ToolTip.visible: whenArea.containsMouse && !body.editingTime
                PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
            }
        }
    }

    // The middle scrolls when the card is taller than the popup; the header
    // and the actions stay.
    QQC2.ScrollView {
        id: middle
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: middleColumn.implicitHeight + Kirigami.Units.largeSpacing * 2
        Layout.minimumHeight: Math.min(Layout.preferredHeight, Kirigami.Units.gridUnit * 4)
        contentWidth: availableWidth
        QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff

    ColumnLayout {
        id: middleColumn
        width: middle.availableWidth - Kirigami.Units.largeSpacing * 2
        x: Kirigami.Units.largeSpacing
        y: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.mediumSpacing

        // The time editor, then for a recurring entry which ones to change.
        Loader {
            Layout.fillWidth: true
            active: body.editingTime && body.pendingTimes === null
            visible: active
            sourceComponent: TimeEditor {
                view: body.card.view
                entry: body.card.entry
                Component.onCompleted: focusFirst()
                onAccepted: value => {
                    if (body.card.recurring) {
                        body.pendingTimes = value;
                    } else {
                        body.saveTimes(value, "all");
                    }
                }
                onCancelled: body.editingTime = false
            }
        }
        Flow {
            Layout.fillWidth: true
            visible: body.pendingTimes !== null
            spacing: Kirigami.Units.smallSpacing

            PlasmaComponents.Label {
                height: onlyThis.height
                verticalAlignment: Text.AlignVCenter
                text: i18nc("@info", "This repeats. Change:")
                font.weight: Font.DemiBold
            }
            // The safer choice first, with the focus: Enter changes only this one.
            PlasmaComponents.Button {
                id: onlyThis
                text: body.card.entry ? i18nc("@action:button %1 is a date", "Only %1", body.card.view.formatShortDate(body.card.entry.startDateTime)) : ""
                onVisibleChanged: if (visible) forceActiveFocus()
                onClicked: body.saveTimes(body.pendingTimes, "occurrence")
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
            }
            PlasmaComponents.Button {
                text: i18nc("@action:button", "All of them")
                onClicked: body.saveTimes(body.pendingTimes, "all")
            }
            PlasmaComponents.ToolButton {
                text: i18nc("@action:button", "Cancel")
                onClicked: {
                    body.pendingTimes = null;
                    body.editingTime = false;
                }
            }
        }

        // Keeps the height of a short card while the details load.
        PlasmaComponents.Label {
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 3
            visible: body.card.details === null
            text: i18nc("@info", "Loading…")
            color: body.card.view.mutedTextColor
        }

        // Repeat rule and calendar.
        RowLayout {
            Layout.fillWidth: true
            visible: body.card.details !== null
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Icon {
                visible: body.card.recurring
                source: "media-playlist-repeat"
                implicitWidth: Kirigami.Units.iconSizes.small
                implicitHeight: implicitWidth
            }
            PlasmaComponents.Label {
                visible: body.card.recurring
                Layout.fillWidth: true
                text: body.card.details ? body.card.details.repeat : ""
                wrapMode: Text.Wrap
                color: body.card.view.mutedTextColor
                textFormat: Text.PlainText
            }
            Rectangle {
                implicitWidth: Kirigami.Units.smallSpacing * 2
                implicitHeight: implicitWidth
                radius: width / 2
                color: body.card.details && body.card.details.calendarColor ? body.card.details.calendarColor : body.card.headerColor
            }
            PlasmaComponents.Label {
                Layout.fillWidth: !body.card.recurring
                text: body.card.details && body.card.details.calendarName ? body.card.details.calendarName : ""
                elide: Text.ElideRight
                color: body.card.view.mutedTextColor
                textFormat: Text.PlainText
            }
        }

        // Online meeting.
        RowLayout {
            visible: body.card.details !== null && body.card.details.joinUrl !== ""
            spacing: Kirigami.Units.largeSpacing
            readonly property var countdown: body.card.entry ? body.card.view.startsIn(body.card.entry) : ({ text: "", urgent: false, ended: false })

            JoinButton {
                service: body.card.details ? body.card.details.joinService : ""
                url: body.card.details ? body.card.details.joinUrl : ""
                primary: parent.countdown.ended !== true
                onClicked: body.card.close()
            }
            PlasmaComponents.Label {
                readonly property var countdown: parent.countdown
                text: countdown.text
                color: countdown.urgent ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
                font.weight: countdown.urgent ? Font.DemiBold : Font.Normal
                textFormat: Text.PlainText
            }
            PlasmaComponents.ToolButton {
                visible: body.card.details !== null && !!body.card.details.phoneUrl
                text: i18nc("@action:button", "By phone")
                icon.name: "call-start-symbolic"
                onClicked: Qt.openUrlExternally(body.card.details.phoneUrl)
                PlasmaComponents.ToolTip.text: i18nc("@info:tooltip", "Phone numbers and PIN to join by phone")
                PlasmaComponents.ToolTip.visible: hovered
                PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
            }
        }

        // Place.
        RowLayout {
            Layout.fillWidth: true
            visible: body.card.details !== null && body.card.details.location !== ""
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Icon {
                source: "mark-location"
                implicitWidth: Kirigami.Units.iconSizes.small
                implicitHeight: implicitWidth
            }
            PlasmaComponents.Label {
                Layout.fillWidth: true
                text: body.card.details ? body.card.details.locationHtml : ""
                textFormat: Text.StyledText
                wrapMode: Text.Wrap
                onLinkActivated: link => Qt.openUrlExternally(link)
                HoverHandler {
                    cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor
                }
            }
            PlasmaComponents.ToolButton {
                // A link is not a place on a map.
                visible: body.card.details !== null && !/^\s*(https?:\/\/|www\.)/i.test(body.card.details.location)
                text: i18nc("@action:button", "Map")
                icon.name: "map-flat"
                onClicked: Qt.openUrlExternally("https://www.openstreetmap.org/search?query=" + encodeURIComponent(body.card.details.location))
            }
        }

        // Description.
        PlasmaComponents.Label {
            id: descriptionLabel
            Layout.fillWidth: true
            visible: body.card.details !== null && body.card.details.descriptionHtml !== "" && !body.card.details.descriptionIsJoinLink
            text: body.card.details ? body.card.details.descriptionHtml : ""
            textFormat: Text.StyledText
            wrapMode: Text.Wrap
            maximumLineCount: 6
            elide: Text.ElideRight
            opacity: 0.9
            onLinkActivated: link => Qt.openUrlExternally(link)
            HoverHandler {
                cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor
            }
        }

        // A long description continues in the day list.
        PlasmaComponents.ToolButton {
            visible: descriptionLabel.visible && descriptionLabel.truncated
            text: i18nc("@action:button show the whole description", "Show all")
            icon.name: "go-down"
            onClicked: {
                body.card.view.editEntry(body.card.entry, body.card.day);
                body.card.close();
            }
        }

        // The entry's own link and attachments.
        EntryLinks {
            Layout.fillWidth: true
            info: body.card.details
        }

        // People.
        AttendeeChips {
            Layout.fillWidth: true
            visible: body.card.details !== null && body.card.details.attendees.length > 0
            view: body.card.view
            attendees: body.card.details ? body.card.details.attendees : []
            organizerEmail: body.card.details && body.card.details.organizerEmail ? body.card.details.organizerEmail : ""
        }

        // Reminders.
        RowLayout {
            Layout.fillWidth: true
            visible: body.card.details !== null && body.card.details.reminderMinutes.length > 0
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Icon {
                source: "notifications"
                implicitWidth: Kirigami.Units.iconSizes.small
                implicitHeight: implicitWidth
            }
            PlasmaComponents.Label {
                Layout.fillWidth: true
                text: body.card.details ? body.card.details.reminderMinutes.map(m => body.card.view.reminderText(m)).join(" · ") : ""
                wrapMode: Text.Wrap
                color: body.card.view.mutedTextColor
                textFormat: Text.PlainText
            }
        }

    }
    }

    Kirigami.Separator {
        Layout.fillWidth: true
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.largeSpacing
        Layout.topMargin: Kirigami.Units.smallSpacing

        // Actions.
        Flow {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            PlasmaComponents.Button {
                text: i18nc("@action:button", "Edit…")
                icon.name: "document-edit"
                onClicked: {
                    body.card.view.editEntry(body.card.entry, body.card.day, true);
                    body.card.close();
                }
            }
            PlasmaComponents.Button {
                visible: body.card.isTask
                readonly property bool done: body.card.entry !== null && body.card.view.isDone(body.card.entry)
                text: done ? i18nc("@action:button", "Mark not done") : i18nc("@action:button", "Mark done")
                icon.name: done ? "edit-undo" : "checkmark"
                onClicked: {
                    body.card.view.toggleDone(body.card.entry, !done);
                    body.card.close();
                }
            }
            PlasmaComponents.Button {
                text: i18nc("@action:button", "Open in Merkuro")
                icon.name: "org.kde.merkuro.calendar"
                onClicked: {
                    body.card.view.taskActions.openInMerkuro();
                    body.card.close();
                }
            }
            PlasmaComponents.Button {
                text: i18nc("@action:button", "Delete…")
                icon.name: "edit-delete"
                onClicked: {
                    if (body.card.recurring) {
                        deleteMenu.popup();
                    } else {
                        body.card.view.taskActions.deleteEntry(body.card.entry.title, body.card.entry.endDateTime);
                        body.card.close();
                    }
                }

                PlasmaComponents.Menu {
                    id: deleteMenu
                    PlasmaComponents.MenuItem {
                        text: i18nc("@action:inmenu", "Delete this occurrence")
                        onTriggered: {
                            body.card.view.taskActions.deleteOccurrence(body.card.entry.title, body.card.entry.endDateTime, body.card.entry.startDateTime);
                            body.card.close();
                        }
                    }
                    PlasmaComponents.MenuItem {
                        text: i18nc("@action:inmenu", "Delete series")
                        onTriggered: {
                            body.card.view.taskActions.deleteEntry(body.card.entry.title, body.card.entry.endDateTime);
                            body.card.close();
                        }
                    }
                }
            }
        }
    }
}
