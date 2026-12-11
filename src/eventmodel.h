/*
 * SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#pragma once

#include <Akonadi/CalendarBase>
#include <Akonadi/Collection>
#include <QList>

class QTimer;
class KJob;

namespace Akonadi
{
class Monitor;
}

class EventModel : public Akonadi::CalendarBase
{
    Q_OBJECT
public:
    explicit EventModel(QObject *parent = nullptr);
    ~EventModel() override;

    [[nodiscard]] QList<Akonadi::Collection> collections() const;

    /// The collection with its attributes (colour, display name) as fetched
    /// from Akonadi, or an id-only collection if it is not shown.
    [[nodiscard]] Akonadi::Collection collection(qint64 id) const;

    /// Calendars chosen in the settings. Ids that no longer exist are
    /// ignored; if none of them exists, every calendar is shown.
    void setConfiguredCalendars(const QList<qint64> &ids);

Q_SIGNALS:
    /// A shown collection was added, removed or changed (for example its colour).
    void collectionsChanged();

private Q_SLOTS:
    void onItemsReceived(const Akonadi::Item::List &items);

private:
    void createMonitor();
    void resolveCollections();
    void onCollectionsFetched(KJob *job);
    void scheduleResolve(const QString &reason);
    void addCalendar(const Akonadi::Collection &col);
    void removeCalendar(const Akonadi::Collection &col);
    void populateCollection(const Akonadi::Collection &col);
    void removeCollection(const Akonadi::Collection &col);

    QList<qint64> mConfiguredIds;
    QList<Akonadi::Collection> mCols;
    Akonadi::Monitor *mMonitor = nullptr;
    Akonadi::Monitor *mCollectionMonitor = nullptr;
    QTimer *mResolveTimer = nullptr;
    KJob *mResolveJob = nullptr;
    bool mResolveAgain = false;
    int mResolveFailures = 0;
    QMap<Akonadi::Collection::Id, KJob *> mFetchJobs;
};
