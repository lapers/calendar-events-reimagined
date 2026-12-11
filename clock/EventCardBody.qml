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
                text: body.card.entry ? body.card.entry.title : ""
                font.pixelSize: Kirigami.Theme.defaultFont.pixelSize * 1.2
                font.weight: Font.DemiBold
                font.strikeout: body.card.entry !== null && body.card.view.isDimmed(body.card.entry)
                color: body.card.view.textOnFill(body.card.headerColor)
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
            PlasmaComponents.Label {
                Layout.fillWidth: true
                text: body.card.entry ? body.card.view.whenText(body.card.entry, body.card.day) : ""
                color: body.card.view.textOnFill(body.card.headerColor)
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.mediumSpacing

        PlasmaComponents.Label {
            Layout.fillWidth: true
            visible: body.card.details === null
            text: i18nc("@info", "Loading…")
            opacity: 0.7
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
                opacity: 0.8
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
                opacity: 0.8
                textFormat: Text.PlainText
            }
        }

        // Online meeting.
        RowLayout {
            visible: body.card.details !== null && body.card.details.joinUrl !== ""
            spacing: Kirigami.Units.largeSpacing

            PlasmaComponents.Button {
                icon.name: "call-start"
                text: body.card.details ? i18nc("@action:button %1 is a service like Microsoft Teams", "Join %1", body.card.details.joinService) : ""
                highlighted: true
                onClicked: {
                    Qt.openUrlExternally(body.card.details.joinUrl);
                    body.card.close();
                }
            }
            PlasmaComponents.Label {
                readonly property var countdown: body.card.entry ? body.card.view.startsIn(body.card.entry) : ({ text: "", urgent: false })
                text: countdown.text
                color: countdown.urgent ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
                font.weight: countdown.urgent ? Font.DemiBold : Font.Normal
                textFormat: Text.PlainText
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
                text: body.card.details ? body.card.view.linkify(body.card.details.location) : ""
                textFormat: Text.StyledText
                wrapMode: Text.Wrap
                onLinkActivated: link => Qt.openUrlExternally(link)
            }
            PlasmaComponents.ToolButton {
                text: i18nc("@action:button", "Map")
                icon.name: "map-flat"
                onClicked: Qt.openUrlExternally("https://www.openstreetmap.org/search?query=" + encodeURIComponent(body.card.details.location))
            }
        }

        // Description.
        PlasmaComponents.Label {
            Layout.fillWidth: true
            visible: body.card.details !== null && body.card.details.description !== ""
            text: body.card.details ? body.card.view.linkify(body.card.details.description) : ""
            textFormat: Text.StyledText
            wrapMode: Text.Wrap
            maximumLineCount: 6
            elide: Text.ElideRight
            opacity: 0.9
            onLinkActivated: link => Qt.openUrlExternally(link)
        }

        // People.
        Flow {
            Layout.fillWidth: true
            visible: body.card.details !== null && body.card.details.attendees.length > 0
            spacing: Kirigami.Units.smallSpacing

            Repeater {
                model: body.card.details ? body.card.details.attendees : []

                delegate: Rectangle {
                    id: chip
                    required property var modelData
                    implicitWidth: personRow.implicitWidth + Kirigami.Units.largeSpacing
                    implicitHeight: personRow.implicitHeight + 4
                    radius: height / 2
                    // A soft fill instead of an outline: the names are what matters.
                    color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.08)

                    RowLayout {
                        id: personRow
                        anchors.centerIn: parent
                        spacing: Kirigami.Units.smallSpacing
                        Rectangle {
                            implicitWidth: Kirigami.Units.smallSpacing * 2
                            implicitHeight: implicitWidth
                            radius: width / 2
                            color: body.card.view.answerColor(chip.modelData.status)
                        }
                        PlasmaComponents.Label {
                            text: chip.modelData.name
                            font: Kirigami.Theme.smallFont
                            textFormat: Text.PlainText
                        }
                    }
                    PlasmaComponents.ToolTip.text: modelData.email + " · " + body.card.view.answerText(modelData.status)
                    PlasmaComponents.ToolTip.visible: chipHover.hovered
                    HoverHandler {
                        id: chipHover
                    }
                }
            }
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
                opacity: 0.8
                textFormat: Text.PlainText
            }
        }

        Kirigami.Separator {
            Layout.fillWidth: true
        }

        // Actions.
        Flow {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            PlasmaComponents.Button {
                text: i18nc("@action:button", "Edit…")
                icon.name: "document-edit"
                onClicked: {
                    body.card.view.editEntry(body.card.entry, body.card.day);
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
