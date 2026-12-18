/*
    SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// "Join Google Meet": the main action of a meeting, filled with the accent
// colour. After the meeting has ended it is drawn as an ordinary button.

import QtQuick
import QtQuick.Layouts

import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami

PlasmaComponents.Button {
    id: join

    // "Google Meet", "Microsoft Teams", …
    property string service: ""
    property string url: ""
    // Accent fill while the meeting has not ended.
    property bool primary: true
    // Optional text after the service inside the button ("in 12 min").
    property string status: ""

    readonly property color fill: Kirigami.Theme.highlightColor
    readonly property color ink: contrastOn(fill)

    function contrastOn(c) {
        const lum = v => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4);
        const l = 0.2126 * lum(c.r) + 0.7152 * lum(c.g) + 0.0722 * lum(c.b);
        return (l + 0.05) / 0.0567 >= 1.05 / (l + 0.05) ? "#141414" : "#ffffff";
    }

    text: service !== "" ? i18nc("@action:button %1 is a service like Microsoft Teams", "Join %1", service) : i18nc("@action:button", "Join")
    icon.name: "call-start"
    Accessible.name: text + (status !== "" ? ", " + status : "")
    leftPadding: Kirigami.Units.largeSpacing
    rightPadding: Kirigami.Units.largeSpacing
    topPadding: Kirigami.Units.smallSpacing
    bottomPadding: Kirigami.Units.smallSpacing
    onClicked: if (url !== "") Qt.openUrlExternally(url)

    background: Rectangle {
        radius: Kirigami.Units.cornerRadius
        color: join.primary
            ? (join.down ? Qt.darker(join.fill, 1.15) : join.hovered ? Qt.lighter(join.fill, 1.1) : join.fill)
            : Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, join.hovered ? 0.16 : 0.08)
        border.width: join.visualFocus ? 2 : join.primary ? 0 : 1
        border.color: join.visualFocus ? Kirigami.Theme.focusColor : Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.3)
    }
    contentItem: RowLayout {
        spacing: Kirigami.Units.smallSpacing
        Kirigami.Icon {
            source: join.icon.name
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: implicitWidth
            isMask: true
            color: join.primary ? join.ink : Kirigami.Theme.textColor
        }
        PlasmaComponents.Label {
            text: join.text
            color: join.primary ? join.ink : Kirigami.Theme.textColor
            font.weight: Font.DemiBold
            textFormat: Text.PlainText
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        PlasmaComponents.Label {
            visible: join.status !== ""
            text: join.status
            color: join.primary ? join.ink : Kirigami.Theme.textColor
            opacity: 0.85
            textFormat: Text.PlainText
        }
    }
}
