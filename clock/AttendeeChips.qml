/*
    SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// People of a meeting as chips: the first six, a name (for a bare address,
// the part before "@"), and the answer as a glyph as well as a colour
// (✓ accepted, ? maybe, ✕ declined, · no answer). The organiser comes first;
// when two people would show the same short name, both show the address.
// Above the chips, a count per answer. The full address is in the tooltip;
// "+N more" shows the rest.

import QtQuick
import QtQuick.Layouts

import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami

Flow {
    id: chips

    // The CalendarView (answerColor, answerText, readable).
    required property var view
    // [{ name, email, status }]
    property var attendees: []
    // The organiser's address, put first.
    property string organizerEmail: ""
    readonly property var sorted: {
        const key = organizerEmail.toLowerCase();
        return attendees.filter(a => key !== "" && a.email.toLowerCase() === key)
            .concat(attendees.filter(a => key === "" || a.email.toLowerCase() !== key));
    }
    // Short names that more than one person would get.
    readonly property var clashes: {
        const seen = {}, out = {};
        for (const a of attendees) {
            const n = baseName(a);
            if (seen[n]) {
                out[n] = true;
            }
            seen[n] = true;
        }
        return out;
    }
    // "9 accepted · 2 declined · 4 no answer"
    readonly property string summary: {
        const count = s => attendees.filter(a => a.status === s).length;
        const parts = [];
        const accepted = count("accepted"), maybe = count("tentative"), declined = count("declined");
        const none = attendees.length - accepted - maybe - declined;
        if (accepted > 0) parts.push(i18ncp("@info attendee answers", "%1 accepted", "%1 accepted", accepted));
        if (maybe > 0) parts.push(i18ncp("@info attendee answers", "%1 maybe", "%1 maybe", maybe));
        if (declined > 0) parts.push(i18ncp("@info attendee answers", "%1 declined", "%1 declined", declined));
        if (none > 0) parts.push(i18ncp("@info attendee answers", "%1 no answer", "%1 no answer", none));
        return parts.join(" · ");
    }
    property bool showAll: false
    readonly property int limit: 6

    spacing: Kirigami.Units.smallSpacing

    function baseName(person) {
        if (person.name && person.name !== person.email) {
            return person.name;
        }
        const at = person.email.indexOf("@");
        return at > 0 ? person.email.slice(0, at) : person.email;
    }
    function shortName(person) {
        const n = baseName(person);
        return clashes[n] && person.email !== "" ? person.email : n;
    }
    function isOrganizer(person) {
        return organizerEmail !== "" && person.email.toLowerCase() === organizerEmail.toLowerCase();
    }
    function glyph(status) {
        return status === "accepted" ? "✓" : status === "tentative" ? "?" : status === "declined" ? "✕" : "·";
    }

    // Shown from three people on, where counting the chips gets slow.
    PlasmaComponents.Label {
        width: chips.width
        visible: chips.attendees.length >= 3
        text: chips.summary
        font: Kirigami.Theme.smallFont
        color: chips.view.mutedTextColor
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
    }

    Repeater {
        model: chips.showAll ? chips.sorted : chips.sorted.slice(0, chips.limit)

        delegate: Rectangle {
            id: chip
            required property var modelData
            implicitWidth: Math.min(personRow.implicitWidth + Kirigami.Units.largeSpacing, chips.width)
            implicitHeight: personRow.implicitHeight + 4
            radius: height / 2
            color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.08)
            Accessible.role: Accessible.StaticText
            Accessible.name: chips.shortName(modelData) + (chips.isOrganizer(modelData) ? ", " + i18nc("@info", "organiser") : "") + ", " + chips.view.answerText(modelData.status)

            RowLayout {
                id: personRow
                anchors.centerIn: parent
                width: Math.min(implicitWidth, chip.width - Kirigami.Units.largeSpacing)
                spacing: 3
                PlasmaComponents.Label {
                    text: chips.glyph(chip.modelData.status)
                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                    font.weight: Font.Bold
                    color: chips.view.readable(chips.view.answerColor(chip.modelData.status), chip.color)
                    textFormat: Text.PlainText
                }
                PlasmaComponents.Label {
                    Layout.fillWidth: true
                    text: chips.shortName(chip.modelData)
                    font.pixelSize: Kirigami.Theme.smallFont.pixelSize
                    font.weight: chips.isOrganizer(chip.modelData) ? Font.DemiBold : Font.Normal
                    elide: Text.ElideMiddle
                    textFormat: Text.PlainText
                }
            }
            PlasmaComponents.ToolTip.text: (modelData.name !== modelData.email ? modelData.name + " · " : "") + modelData.email + " · " + chips.view.answerText(modelData.status)
                + (chips.isOrganizer(modelData) ? " · " + i18nc("@info", "organiser") : "")
            PlasmaComponents.ToolTip.visible: chipHover.hovered
            PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
            HoverHandler {
                id: chipHover
            }
        }
    }

    PlasmaComponents.ToolButton {
        visible: chips.attendees.length > chips.limit
        height: implicitHeight
        text: chips.showAll ? i18nc("@action:button", "Fewer") : i18nc("@action:button", "+%1 more", chips.attendees.length - chips.limit)
        font: Kirigami.Theme.smallFont
        onClicked: chips.showAll = !chips.showAll
    }
}
