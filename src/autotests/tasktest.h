/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>

class TaskTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void testSubtaskTitle();
    void testCompletedTaskIsMinor();
    void testOverdueOnToday();
    void testOverdueOff();
    void testOverdueCompletedStaysStruck();
    void testRecurringTaskListedOnce();
    void testTaskWithStartListedOnDueDate();
};
