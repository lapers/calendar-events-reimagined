/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QDateTime>
#include <QHash>
#include <QString>

/**
 * When does a calendar account (an Akonadi resource) need the person?
 *
 * Akonadi resources report a failed sync only as an error signal: the Google
 * resource, for one, stays "Ready" while every fetch fails with "Invalid
 * authentication" and its token refresh fails ("Failed to refresh tokens").
 * The calendar then silently shows old data.
 *
 * The rules, kept free of Akonadi so they can be tested:
 * - a task is the time between the status going to Running and back (one
 *   sync of the Google resource is several tasks: calendars, task lists,
 *   contacts); a task with an error failed (an error outside a task too);
 * - failures less than syncGap apart belong to one sync and count once;
 * - a problem is shown after two failed syncs in a row, so a single network
 *   hiccup says nothing; a resource that reports itself Broken (logged out,
 *   cannot read its password) is a problem at once;
 * - a clean task clears the problem, unless a task of the same sync failed
 *   (contacts may still sync while the calendar does not);
 * - the person is notified once per problem; again only after it was fixed and
 *   came back. Hiding the warning lasts until then too.
 */
namespace AccountProblems
{
/// Failures closer than this (seconds) are one sync.
constexpr qint64 syncGap = 300;

struct State {
    int failedRuns = 0; ///< failed syncs in a row
    QDateTime lastFailure;
    bool inRun = false;
    bool runHadError = false;
    bool broken = false;
    QString message;
    QDateTime since; ///< first failed run of this episode
    bool notified = false;
    bool hidden = false;

    [[nodiscard]] bool isProblem() const
    {
        return broken || failedRuns >= 2;
    }
};

/// Counts a failed task; tasks of one sync count once.
inline void countFailure(State &s, const QDateTime &now)
{
    if (!s.lastFailure.isValid() || s.lastFailure.secsTo(now) >= syncGap) {
        ++s.failedRuns;
    }
    s.lastFailure = now;
}

/// The status of the resource changed. @p running: status Running; @p broken: status Broken.
/// Returns true if what is shown changed.
inline bool statusChanged(State &s, bool running, bool broken, const QString &statusMessage, const QDateTime &now)
{
    const bool wasProblem = s.isProblem();
    if (broken) {
        if (!s.broken) {
            s.broken = true;
            if (!s.since.isValid()) {
                s.since = now;
            }
        }
        if (!statusMessage.isEmpty()) {
            s.message = statusMessage;
        }
    } else if (running) {
        if (!s.inRun) {
            s.inRun = true;
            s.runHadError = false;
        }
    } else if (s.inRun) {
        // A run ended.
        s.inRun = false;
        if (s.runHadError) {
            countFailure(s, now);
        } else if (!s.lastFailure.isValid() || s.lastFailure.secsTo(now) >= syncGap) {
            // Clean task, and no task of this sync failed: all is well again.
            s = State{};
        }
    } else if (s.broken) {
        // Broken -> Idle without a run: the resource was set up again.
        s.broken = false;
        if (s.failedRuns == 0) {
            s = State{};
        }
    }
    return wasProblem != s.isProblem();
}

/// The resource reported an error. Returns true if what is shown changed.
inline bool error(State &s, const QString &message, const QDateTime &now)
{
    const bool wasProblem = s.isProblem();
    const QString old = s.message;
    if (!message.isEmpty()) {
        s.message = message;
    }
    if (!s.since.isValid()) {
        s.since = now;
    }
    if (s.inRun) {
        s.runHadError = true;
    } else {
        countFailure(s, now);
    }
    return wasProblem != s.isProblem() || (s.isProblem() && old != s.message);
}

/// Whether the message points at the sign-in (so the action is "Sign in again").
inline bool looksLikeSignIn(const State &s)
{
    if (s.broken) {
        return true;
    }
    static const char *const words[] = {"auth", "token", "logged out", "log in", "login", "sign in", "password", "credential", "unauthori", "401", "403"};
    const QString m = s.message.toLower();
    for (const char *w : words) {
        if (m.contains(QLatin1String(w))) {
            return true;
        }
    }
    return false;
}
}
