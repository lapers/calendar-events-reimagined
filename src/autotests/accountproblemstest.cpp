/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "accountproblemstest.h"
#include "accountproblems.h"

#include <QTest>

using namespace AccountProblems;

namespace
{
const QDateTime t0(QDate(2026, 12, 12), QTime(2, 44));

/// One sync run, like the Google resource does it: Running, maybe an error, Idle.
void run(State &s, const QString &error, const QDateTime &when)
{
    statusChanged(s, true, false, QStringLiteral("Retrieving collections"), when);
    if (!error.isEmpty()) {
        AccountProblems::error(s, error, when);
    }
    statusChanged(s, false, false, QStringLiteral("Ready"), when);
}
}

void AccountProblemsTest::oneFailedRunIsQuiet()
{
    State s;
    run(s, QStringLiteral("Host not found"), t0);
    QCOMPARE(s.failedRuns, 1);
    QVERIFY(!s.isProblem());
}

void AccountProblemsTest::twoFailedRunsShowAProblem()
{
    State s;
    run(s, QStringLiteral("Failed to refresh tokens"), t0);
    run(s, QStringLiteral("Failed to refresh tokens"), t0.addSecs(3600));
    QVERIFY(s.isProblem());
    QCOMPARE(s.since, t0);
    QCOMPARE(s.message, QStringLiteral("Failed to refresh tokens"));
    // Several errors in one run count once.
    State t;
    statusChanged(t, true, false, {}, t0);
    error(t, QStringLiteral("a"), t0);
    error(t, QStringLiteral("b"), t0);
    statusChanged(t, false, false, {}, t0);
    QCOMPARE(t.failedRuns, 1);
}

void AccountProblemsTest::cleanRunClearsAndAllowsANewNotice()
{
    State s;
    run(s, QStringLiteral("Failed to refresh tokens"), t0);
    run(s, QStringLiteral("Failed to refresh tokens"), t0.addSecs(3600));
    QVERIFY(s.isProblem());
    s.notified = true;
    s.hidden = true;
    run(s, QString(), t0.addDays(1));
    QVERIFY(!s.isProblem());
    QVERIFY(!s.notified);
    QVERIFY(!s.hidden);
    QVERIFY(!s.since.isValid());
}

void AccountProblemsTest::brokenIsAProblemAtOnce()
{
    State s;
    QVERIFY(statusChanged(s, false, true, QStringLiteral("Account has been logged out."), t0));
    QVERIFY(s.isProblem());
    QCOMPARE(s.message, QStringLiteral("Account has been logged out."));
    // Set up again: Idle without a run.
    QVERIFY(statusChanged(s, false, false, QStringLiteral("Ready"), t0));
    QVERIFY(!s.isProblem());
}

void AccountProblemsTest::errorOutsideARunCounts()
{
    State s;
    error(s, QStringLiteral("Failed to refresh tokens"), t0);
    QVERIFY(!s.isProblem());
    QVERIFY(error(s, QStringLiteral("Failed to refresh tokens"), t0.addSecs(900)));
    QVERIFY(s.isProblem());
}

void AccountProblemsTest::tasksOfOneSyncCountOnce()
{
    // One Google sync: calendars, task lists and contacts fail a few seconds apart.
    State s;
    run(s, QStringLiteral("Invalid authentication."), t0);
    run(s, QStringLiteral("Invalid authentication."), t0.addSecs(2));
    run(s, QStringLiteral("Invalid authentication."), t0.addSecs(4));
    QCOMPARE(s.failedRuns, 1);
    QVERIFY(!s.isProblem());
    // The next sync fails too: now it is a problem.
    run(s, QStringLiteral("Invalid authentication."), t0.addSecs(3600));
    QVERIFY(s.isProblem());
    // Contacts sync in the same burst while the calendar fails: still a problem.
    run(s, QString(), t0.addSecs(3603));
    QVERIFY(s.isProblem());
    // A whole clean sync later: cleared.
    run(s, QString(), t0.addSecs(7200));
    QVERIFY(!s.isProblem());
}

void AccountProblemsTest::signInWording()
{
    State s;
    s.message = QStringLiteral("Failed to refresh tokens");
    QVERIFY(looksLikeSignIn(s));
    s.message = QStringLiteral("Invalid authentication.");
    QVERIFY(looksLikeSignIn(s));
    s.message = QStringLiteral("Host not found");
    QVERIFY(!looksLikeSignIn(s));
    s.broken = true;
    QVERIFY(looksLikeSignIn(s));
}

QTEST_GUILESS_MAIN(AccountProblemsTest)
