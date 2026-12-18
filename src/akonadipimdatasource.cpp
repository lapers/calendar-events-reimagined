/*
 * SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#include "akonadipimdatasource.h"
#include "diagnostics.h"
#include "eventmodel.h"
#include "pimeventsplugin_debug.h"
#include "settingschangenotifier.h"
#include "taskregistry.h"

#include <KCalendarCore/Event>
#include <KCalendarCore/Todo>

#include <QCoreApplication>
#include <QVariantMap>

#include <Akonadi/AttributeFactory>
#include <Akonadi/CollectionColorAttribute>

#include <KConfigGroup>
#include <KSharedConfig>

#include <QColor>

AkonadiPimDataSource::AkonadiPimDataSource(QObject *parent)
    : QObject(parent)
    , mCalendar(new EventModel(this))
{
    Akonadi::AttributeFactory::registerAttribute<Akonadi::CollectionColorAttribute>();

    connect(SettingsChangeNotifier::self(), &SettingsChangeNotifier::settingsChanged, this, &AkonadiPimDataSource::onSettingsChanged);
    connect(mCalendar, &EventModel::collectionsChanged, this, [this]() {
        mColorCache.clear();
        publishCalendars();
    });

    onSettingsChanged();
}

AkonadiPimDataSource::~AkonadiPimDataSource() = default;

qint64 AkonadiPimDataSource::akonadiIdForIncidence(const KCalendarCore::Incidence::Ptr &incidence) const
{
    return mCalendar->item(incidence).id();
}

KCalendarCore::Calendar *AkonadiPimDataSource::calendar() const
{
    return mCalendar;
}

QString AkonadiPimDataSource::calendarColorForIncidence(const KCalendarCore::Incidence::Ptr &incidence) const
{
    const auto &item = mCalendar->item(incidence);
    if (!item.isValid()) {
        return {};
    }

    const auto id = item.parentCollection().id();
    auto it = mColorCache.constFind(id);
    if (it == mColorCache.cend()) {
        it = mColorCache.insert(id, colorForCollection(mCalendar->collection(id)));
    }
    return it->name();
}

// Colour of a calendar, in this order: the colour stored with the collection
// (for CalDAV and Google this is the colour from the server), the colour set
// in KOrganizer (eventviewsrc), and finally a colour derived from the id, so
// it stays the same between runs. The plugin never writes a colour back: the
// upstream code stored a random colour on the collection, and the resource
// then pushed it to the server, changing the calendar colour on every device.
QColor AkonadiPimDataSource::colorForCollection(const Akonadi::Collection &collection) const
{
    const auto id = collection.id();
    QColor color;
    QString source;

    if (const auto colorAttr = collection.attribute<Akonadi::CollectionColorAttribute>(); colorAttr && colorAttr->color().isValid()) {
        color = colorAttr->color();
        source = QStringLiteral("server (collection attribute)");
    }

    if (!color.isValid()) {
        const KConfigGroup resourcesColors(KSharedConfig::openConfig(QStringLiteral("eventviewsrc")), QStringLiteral("Resources Colors"));
        const QString key = QString::number(id);
        if (resourcesColors.hasKey(key)) {
            color = resourcesColors.readEntry(key, QColor());
            source = QStringLiteral("eventviewsrc");
        }
    }

    if (!color.isValid()) {
        // Golden-angle hue steps keep neighbouring ids apart.
        color = QColor::fromHsl(int((id * 137) % 360), 150, 140);
        source = QStringLiteral("generated from id");
    }

    const QString name = collection.displayName().isEmpty() ? collection.name() : collection.displayName();
    qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << "Colour of calendar" << id << name << "is" << color.name() << "from" << source;
    Diagnostics::breadcrumb(QStringLiteral("colour of %1: %2 (%3)").arg(id).arg(color.name(), source));
    return color;
}

void AkonadiPimDataSource::publishCalendars() const
{
    QVariantList list;
    QVariantList shown;
    const auto collections = mCalendar->collections();
    for (const auto &col : collections) {
        shown << QVariantMap{{QStringLiteral("id"), col.id()}, {QStringLiteral("resource"), col.resource()}};
        if (!(col.rights() & Akonadi::Collection::CanCreateItem)) {
            continue;
        }
        const QStringList mimeTypes = col.contentMimeTypes();
        list << QVariantMap{
            {QStringLiteral("id"), col.id()},
            {QStringLiteral("name"), col.displayName().isEmpty() ? col.name() : col.displayName()},
            {QStringLiteral("color"), colorForCollection(col).name()},
            {QStringLiteral("events"), mimeTypes.contains(KCalendarCore::Event::eventMimeType())},
            {QStringLiteral("tasks"), mimeTypes.contains(KCalendarCore::Todo::todoMimeType())},
        };
    }
    if (qApp) {
        qApp->setProperty(TaskRegistry::calendarsPropertyName(), list);
        qApp->setProperty(TaskRegistry::shownCollectionsPropertyName(), shown);
    }
}

int AkonadiPimDataSource::overdueDays() const
{
    return mOverdueDays;
}

void AkonadiPimDataSource::onSettingsChanged()
{
    const auto config = KSharedConfig::openConfig();
    const auto group = config->group(QStringLiteral("PIMEventsPlugin"));
    const QList<qint64> calendars = group.readEntry(QStringLiteral("calendars"), QList<qint64>());
    mOverdueDays = qMax(0, group.readEntry(QStringLiteral("overdueDays"), int(DefaultOverdueDays)));
    qCInfo(PIMEVENTSPLUGIN_LOG) << "Settings: overdue tasks shown for" << mOverdueDays << "days";
    mColorCache.clear();
    mCalendar->setConfiguredCalendars(calendars);
}

#include "moc_akonadipimdatasource.cpp"
