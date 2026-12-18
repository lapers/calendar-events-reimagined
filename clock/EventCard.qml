/*
    SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// The card that opens next to an entry clicked in the month: what, when,
// where, the meeting link, people, reminders, and the main actions.
// Editing happens in the day panel (EntryDetails), opened by "Edit…".

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2

import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami

QQC2.Popup {
    id: card

    // The CalendarView (helpers, taskActions, entry menu).
    required property var view

    property var entry: null
    property date day
    property var details: null

    readonly property bool isTask: entry !== null && view.kindOf(entry) === 2
    readonly property bool recurring: details !== null && details.recurring === true
    readonly property color headerColor: entry && entry.eventColor ? entry.eventColor : Kirigami.Theme.highlightColor

    width: Math.min(Kirigami.Units.gridUnit * 22, parent ? parent.width - Kirigami.Units.largeSpacing * 2 : 400)
    // Never taller than the popup: the middle of the card scrolls.
    height: Math.min(implicitHeight, parent ? parent.height - Kirigami.Units.smallSpacing * 2 : implicitHeight)
    padding: 0
    focus: true
    closePolicy: QQC2.Popup.CloseOnEscape | QQC2.Popup.CloseOnPressOutside

    function openFor(ev, onDay, item) {
        entry = ev;
        day = onDay;
        details = null;
        const below = item.mapToItem(parent, 0, item.height);
        const above = item.mapToItem(parent, 0, 0);
        x = Math.max(Kirigami.Units.smallSpacing, Math.min(parent.width - width - Kirigami.Units.smallSpacing, below.x));
        // Below the entry when it fits, else above it (height is known once open).
        placeBelowY = below.y + 2;
        placeAboveY = above.y - 2;
        y = placeBelowY;
        view.taskActions.requestDetails(ev.title, ev.endDateTime);
        // Open when the details are there (usually at once), so the card
        // appears at its final size; after 600 ms with what is known.
        openTimer.restart();
    }

    property real placeBelowY: 0
    property real placeAboveY: 0
    // Below the entry if it fits, else above, else as close as the popup allows.
    onHeightChanged: {
        const margin = Kirigami.Units.smallSpacing;
        if (placeBelowY + height <= parent.height - margin) {
            y = placeBelowY;
        } else if (placeAboveY - height >= margin) {
            y = placeAboveY - height;
        } else {
            y = Math.max(margin, parent.height - height - margin);
        }
    }

    Timer {
        id: openTimer
        interval: 600
        onTriggered: card.open()
    }

    Connections {
        target: card.view.taskActions
        function onDetailsReady(title: string, endMs: real, d: var) {
            if (card.entry && title === card.entry.title && endMs === card.entry.endDateTime.getTime()) {
                card.details = d;
                openTimer.stop();
                card.open();
            }
        }
    }

    background: Rectangle {
        color: Kirigami.Theme.backgroundColor
        radius: Kirigami.Units.cornerRadius
        border.color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.25)
    }

    contentItem: EventCardBody {
        card: card
    }
}
