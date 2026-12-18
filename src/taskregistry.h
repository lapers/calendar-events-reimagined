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
    // v2: a pointer to a shared table (v1 stored a QVariantHash, copied on every insert).
    return "PIMEventsReimaginedTaskRegistryV2";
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

/// The table, shared by the plugin and the QML module in the same process
/// through a pointer kept on the application object. Both libraries are
/// built from this header, so the layout is the same.
inline QHash<QString, Entry> *table()
{
    if (!qApp) {
        return nullptr;
    }
    const QVariant v = qApp->property(propertyName());
    if (v.isValid()) {
        return reinterpret_cast<QHash<QString, Entry> *>(v.value<quintptr>());
    }
    auto *created = new QHash<QString, Entry>; // lives as long as the process
    qApp->setProperty(propertyName(), QVariant::fromValue(reinterpret_cast<quintptr>(created)));
    return created;
}

inline void insert(const QString &title, const QDateTime &end, qint64 itemId, Kind kind, bool recurring)
{
    auto *t = table();
    if (!t || itemId <= 0) {
        return;
    }
    t->insert(key(title, end), Entry{itemId, kind, recurring});
}

/// The entry with this title and end time (itemId 0 if unknown).
inline Entry find(const QString &title, const QDateTime &end)
{
    const auto *t = table();
    return t ? t->value(key(title, end)) : Entry{};
}

/// Calendars the plugin shows, for the edit sheet: a list of maps with
/// id, name, color, events (bool), tasks (bool). Written by the plugin.
inline const char *calendarsPropertyName()
{
    return "PIMEventsReimaginedCalendars";
}

/// qApp property: every calendar the clock shows, as {id, resource}; the popup
/// asks Akonadi to sync them when it opens (AccountWatch::refreshCalendars).
inline const char *shownCollectionsPropertyName()
{
    return "PIMEventsReimaginedShownCollections";
}
}
