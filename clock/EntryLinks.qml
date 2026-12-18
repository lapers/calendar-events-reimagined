/*
    SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// The entry's own link and its attached links (documents, agendas), shown
// in the EventCard and in the unfolded entry of the day list.

import QtQuick
import QtQuick.Layouts

import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: links

    // details from TaskActions.detailsReady, or null while loading.
    required property var info
    readonly property var attachments: info && info.attachments ? info.attachments : []
    readonly property string link: info && info.linkHtml ? info.linkHtml : ""

    visible: link !== "" || attachments.length > 0
    spacing: Kirigami.Units.smallSpacing

    RowLayout {
        Layout.fillWidth: true
        visible: links.link !== ""
        spacing: Kirigami.Units.smallSpacing

        Kirigami.Icon {
            source: "link"
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: implicitWidth
        }
        PlasmaComponents.Label {
            Layout.fillWidth: true
            text: links.link
            textFormat: Text.StyledText
            elide: Text.ElideRight
            onLinkActivated: link => Qt.openUrlExternally(link)
            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        visible: links.attachments.length > 0
        spacing: Kirigami.Units.smallSpacing

        Kirigami.Icon {
            Layout.alignment: Qt.AlignTop
            source: "mail-attachment"
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: implicitWidth
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Repeater {
                model: links.attachments

                delegate: PlasmaComponents.Label {
                    required property var modelData
                    Layout.fillWidth: true
                    text: '<a href="' + modelData.url.replace(/&/g, "&amp;").replace(/"/g, "&quot;") + '">'
                        + modelData.label.replace(/&/g, "&amp;").replace(/</g, "&lt;") + "</a>"
                    textFormat: Text.StyledText
                    elide: Text.ElideRight
                    onLinkActivated: link => Qt.openUrlExternally(link)
                    PlasmaComponents.ToolTip.text: modelData.url
                    PlasmaComponents.ToolTip.visible: attachmentHover.hovered
                    PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
                    HoverHandler {
                        id: attachmentHover
                        cursorShape: Qt.PointingHandCursor
                    }
                }
            }
        }
    }
}
