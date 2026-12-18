/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>

class DateFormatsTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void shortDates_data();
    void shortDates();
    void systemFollowsTheLocale();
    void badCustomFallsBack();
    void longDatesFollowTheOrder();
};
