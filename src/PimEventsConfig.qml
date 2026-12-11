/*
 * SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.plasma.PimCalendarsReimagined
import org.kde.kirigamiaddons.delegates as Delegates
import org.kde.kitemmodels
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCMUtils

KCMUtils.ScrollViewKCM {
    id: pimEventsConfig

    signal configurationChanged

    function saveConfig() {
        calendarModel.saveConfig();
    }

    header: Kirigami.FormLayout {
        RowLayout {
            Kirigami.FormData.label: i18nc("@label:spinbox", "Overdue tasks:")
            spacing: Kirigami.Units.smallSpacing

            QQC2.SpinBox {
                id: overdueDaysSpinBox
                from: 0
                to: 365
                value: calendarModel.overdueDays
                Accessible.name: i18nc("@label:spinbox", "Days overdue tasks stay on today's list")
                onValueModified: {
                    calendarModel.overdueDays = value;
                    pimEventsConfig.configurationChanged();
                }
            }
            QQC2.Label {
                text: i18nc("@label after a number of days", "days on today's list")
            }
        }
        QQC2.ComboBox {
            Kirigami.FormData.label: i18nc("@label:listbox", "Day panel:")
            textRole: "text"
            valueRole: "value"
            model: [
                { text: i18nc("@item:inlistbox day panel position", "Over the month, opens on a click"), value: "overlay" },
                { text: i18nc("@item:inlistbox day panel position", "Left of the month, always shown"), value: "left" },
            ]
            Component.onCompleted: currentIndex = indexOfValue(calendarModel.panelPosition)
            onActivated: {
                calendarModel.panelPosition = currentValue;
                pimEventsConfig.configurationChanged();
            }
        }
        QQC2.ComboBox {
            Kirigami.FormData.label: i18nc("@label:listbox", "Weeks in the month:")
            textRole: "text"
            valueRole: "value"
            model: [
                { text: i18nc("@item:inlistbox number of weeks shown", "As many as the month needs (4 to 6)"), value: "month" },
                { text: i18nc("@item:inlistbox number of weeks shown", "Always 6"), value: "six" },
            ]
            Component.onCompleted: currentIndex = indexOfValue(calendarModel.monthWeeks)
            onActivated: {
                calendarModel.monthWeeks = currentValue;
                pimEventsConfig.configurationChanged();
            }
        }
        QQC2.ComboBox {
            id: dayViewCombo
            Kirigami.FormData.label: i18nc("@label:listbox", "Day opens as:")
            textRole: "text"
            valueRole: "value"
            model: [
                { text: i18nc("@item:inlistbox day panel view", "List"), value: "list" },
                { text: i18nc("@item:inlistbox day panel view", "Timeline"), value: "timeline" },
            ]
            Component.onCompleted: currentIndex = indexOfValue(calendarModel.dayView)
            onActivated: {
                calendarModel.dayView = currentValue;
                pimEventsConfig.configurationChanged();
            }
        }
        QQC2.CheckBox {
            Kirigami.FormData.label: i18nc("@label", "Month:")
            text: i18nc("@option:check", "Dim recurring meetings")
            checked: calendarModel.muteRecurring
            onToggled: {
                calendarModel.muteRecurring = checked;
                pimEventsConfig.configurationChanged();
            }
        }
        QQC2.CheckBox {
            text: i18nc("@option:check", "Show a card when an entry is clicked")
            checked: calendarModel.showCard
            onToggled: {
                calendarModel.showCard = checked;
                pimEventsConfig.configurationChanged();
            }
        }
        QQC2.CheckBox {
            Kirigami.FormData.label: i18nc("@label", "Today:")
            text: i18nc("@option:check", "Show the next meeting and open tasks")
            checked: calendarModel.showNext
            onToggled: {
                calendarModel.showNext = checked;
                pimEventsConfig.configurationChanged();
            }
        }
        QQC2.Label {
            Layout.maximumWidth: Kirigami.Units.gridUnit * 24
            wrapMode: Text.Wrap
            font: Kirigami.Theme.smallFont
            opacity: 0.7
            text: i18nc("@info", "Open tasks due at most this many days ago are listed under today. 0 turns this off.")
        }
    }

    view: ListView {
        currentIndex: -1

        clip: true // Avoid visual glitches
        focus: true // keyboard navigation
        activeFocusOnTab: true // keyboard navigation

        model: KDescendantsProxyModel {
            model: PimCalendarsModel {
                id: calendarModel
            }
        }

        delegate: Delegates.RoundedTreeDelegate {
            id: collection

            required property int collectionId
            required property string name
            required property string iconName

            icon.name: iconName
            text: name

            contentItem: RowLayout {
                QQC2.CheckBox {
                    id: checkbox
                    visible: collection.enabled
                    checked: collection.checked
                    onCheckedChanged: {
                        if (checked === collection.checked) {
                            return;
                        }
                        calendarModel.setChecked(collection.collectionId, checked);
                        pimEventsConfig.configurationChanged();
                    }
                }

                Delegates.DefaultContentItem {
                    itemDelegate: collection
                }
            }
        }
    }
}
