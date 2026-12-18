/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>
#include <QVariantList>

/**
 * QML view of calendar accounts that stopped syncing (see AccountProblems for
 * the rules). One monitor per process watches Akonadi, keeps the state in
 * [PIMEventsPlugin][Accounts] so a restart does not forget it or notify
 * again, and sends one desktop notification per problem.
 */
class AccountWatch : public QObject
{
    Q_OBJECT
    /// Accounts that need the person: id, name, message, since (Date), signIn (bool).
    /// Hidden ones are left out.
    Q_PROPERTY(QVariantList problems READ problems NOTIFY problemsChanged)

public:
    explicit AccountWatch(QObject *parent = nullptr);

    [[nodiscard]] QVariantList problems() const;

    /// Opens the account's settings (where the Google resource signs in again);
    /// once they are accepted, the account syncs at once.
    Q_INVOKABLE void fix(const QString &id);
    /// Hides the warning until the problem is fixed and comes back.
    Q_INVOKABLE void hide(const QString &id);
    /// Asks Akonadi to sync every shown calendar now, at most every 5 minutes:
    /// called when the popup opens, so what it shows is fresh whatever
    /// Akonadi's own interval check does.
    Q_INVOKABLE void refreshCalendars();

Q_SIGNALS:
    void problemsChanged();
};
