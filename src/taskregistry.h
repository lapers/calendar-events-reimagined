/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QCoreApplication>
#include <QDateTime>
#include <QHash>
#include <QString>
#include <QVariant>

/**
 * Lets the clock's QML find the Akonadi item behind an entry in the event
 * list. The clock exposes only title, times, colour and flags of an entry
 * (no UID), so the plugin records "title + end time" -> item for every
 * entry it sends, and the TaskActions QML type looks it up. Both live in
 * plasmashell, in different libraries, so the table is kept as a dynamic
 * property of the application object (same trick as SettingsChangeNotifier).
 */
namespace TaskRegistry
{
enum Kind {
    Unknown = 0,
    Event = 1,
    Task = 2,
};

inline const char *propertyName()
{
    return "PIMEventsReimaginedTaskRegistry";
}

inline QString key(const QString &title, const QDateTime &end)
{
    return title + QChar(0x1f) + QString::number(end.isValid() ? end.toMSecsSinceEpoch() : 0);
}

struct Entry {
    qint64 itemId = 0;
    Kind kind = Unknown;
    bool recurring = false;
};

inline void insert(const QString &title, const QDateTime &end, qint64 itemId, Kind kind, bool recurring)
{
    if (!qApp || itemId <= 0) {
        return;
    }
    QVariantHash table = qApp->property(propertyName()).toHash();
    table.insert(key(title, end), QVariantList{itemId, int(kind), recurring});
    qApp->setProperty(propertyName(), table);
}

/// The entry with this title and end time (itemId 0 if unknown).
inline Entry find(const QString &title, const QDateTime &end)
{
    if (!qApp) {
        return {};
    }
    const QVariantList entry = qApp->property(propertyName()).toHash().value(key(title, end)).toList();
    if (entry.size() != 3) {
        return {};
    }
    return {entry.at(0).toLongLong(), Kind(entry.at(1).toInt()), entry.at(2).toBool()};
}

/// Calendars the plugin shows, for the edit sheet: a list of maps with
/// id, name, color, events (bool), tasks (bool). Written by the plugin.
inline const char *calendarsPropertyName()
{
    return "PIMEventsReimaginedCalendars";
}
}
