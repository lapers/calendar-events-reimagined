/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>

class ItemEditsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void testMoveAllDayTask();
    void testMoveTimedTaskWithStart();
    void testMoveEventKeepsDuration();
    void testEventToAllDayAndBack();
    void testExcludeAndIncludeOccurrence();
    void testExcludeAllDayOccurrence();
    void testMeetingLinks_data();
    void testMeetingLinks();
    void testApplyField();
    void testReminders();
};
