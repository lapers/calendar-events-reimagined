/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>

class AccountProblemsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void oneFailedRunIsQuiet();
    void twoFailedRunsShowAProblem();
    void cleanRunClearsAndAllowsANewNotice();
    void brokenIsAProblemAtOnce();
    void errorOutsideARunCounts();
    void tasksOfOneSyncCountOnce();
    void signInWording();
};
