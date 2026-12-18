/*
 * SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#include "pimcalendarsmodel.h"
#include "dateformats.h"
#include "pimeventsplugin_debug.h"
#include "settingschangenotifier.h"

#include <Akonadi/CollectionFetchScope>
#include <Akonadi/EntityDisplayAttribute>
#include <Akonadi/EntityTreeModel>
#include <Akonadi/Monitor>

#include <KCalendarCore/Event>
#include <KCalendarCore/Todo>

#include <KConfigGroup>
#include <KSharedConfig>

// A stored month text size, or "normal" for anything else (TaskActions reads it the same way).
static QString monthTextSize(const QString &value)
{
    return value == QLatin1String("small") || value == QLatin1String("large") ? value : QStringLiteral("normal");
}

PimCalendarsModel::PimCalendarsModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setSortRole(Qt::DisplayRole);
    setSortCaseSensitivity(Qt::CaseInsensitive);
    setSortLocaleAware(true);

    auto cr = new Akonadi::Monitor(this);
    cr->setMimeTypeMonitored(KCalendarCore::Event::eventMimeType());
    cr->setMimeTypeMonitored(KCalendarCore::Todo::todoMimeType());
    cr->setTypeMonitored(Akonadi::Monitor::Collections);
    cr->collectionFetchScope().setListFilter(Akonadi::CollectionFetchScope::Enabled);

    mEtm = new Akonadi::EntityTreeModel(cr, this);
    mEtm->setItemPopulationStrategy(Akonadi::EntityTreeModel::NoItemPopulation);
    mEtm->setListFilter(Akonadi::CollectionFetchScope::Enabled);
    connect(mEtm, &Akonadi::EntityTreeModel::collectionTreeFetched, this, [this]() {
        sort(0, Qt::AscendingOrder);
    });

    setSourceModel(mEtm);

    auto config = KSharedConfig::openConfig();
    auto group = config->group(QStringLiteral("PIMEventsPlugin"));
    const auto enabledCalendarIds = group.readEntry(QStringLiteral("calendars"), QList<qint64>());
    mEnabledCalendars = QSet<qint64>(enabledCalendarIds.begin(), enabledCalendarIds.end());
    mOverdueDays = qMax(0, group.readEntry(QStringLiteral("overdueDays"), 7));
    mDayView = group.readEntry(QStringLiteral("dayView"), QStringLiteral("list")) == QLatin1String("timeline") ? QStringLiteral("timeline") : QStringLiteral("list");
    mMuteRecurring = group.readEntry(QStringLiteral("muteRecurring"), true);
    mShowNext = group.readEntry(QStringLiteral("showNext"), false);
    mShowCard = group.readEntry(QStringLiteral("showCard"), true);
    mPanelPosition = group.readEntry(QStringLiteral("panelPosition"), QStringLiteral("overlay")) == QLatin1String("left") ? QStringLiteral("left") : QStringLiteral("overlay");
    mMonthWeeks = group.readEntry(QStringLiteral("monthWeeks"), QStringLiteral("month")) == QLatin1String("six") ? QStringLiteral("six") : QStringLiteral("month");
    mDateFormat = group.readEntry(QStringLiteral("dateFormat"), QString());
    mMonthText = monthTextSize(group.readEntry(QStringLiteral("monthText"), QStringLiteral("normal")));
}

QString PimCalendarsModel::monthText() const
{
    return mMonthText;
}

void PimCalendarsModel::setMonthText(const QString &size)
{
    const QString value = monthTextSize(size);
    if (value != mMonthText) {
        mMonthText = value;
        Q_EMIT monthTextChanged();
    }
}

QString PimCalendarsModel::dateFormat() const
{
    return mDateFormat;
}

void PimCalendarsModel::setDateFormat(const QString &format)
{
    const QString value = format.trimmed();
    if (value != mDateFormat) {
        mDateFormat = value;
        Q_EMIT dateFormatChanged();
    }
}

QString PimCalendarsModel::sampleDate(const QString &format) const
{
    // Today, then a date of last year: the year is written only for those.
    const QLocale locale;
    const QDate today = QDate::currentDate();
    return locale.toString(today, DateFormats::shortFormat(format, locale, false)) + QStringLiteral("  ·  ")
        + locale.toString(today.addYears(-1), DateFormats::shortFormat(format, locale, true));
}

QString PimCalendarsModel::monthWeeks() const
{
    return mMonthWeeks;
}

void PimCalendarsModel::setMonthWeeks(const QString &weeks)
{
    const QString value = weeks == QLatin1String("six") ? QStringLiteral("six") : QStringLiteral("month");
    if (value != mMonthWeeks) {
        mMonthWeeks = value;
        Q_EMIT monthWeeksChanged();
    }
}

QString PimCalendarsModel::panelPosition() const
{
    return mPanelPosition;
}

void PimCalendarsModel::setPanelPosition(const QString &position)
{
    const QString value = position == QLatin1String("left") ? QStringLiteral("left") : QStringLiteral("overlay");
    if (value != mPanelPosition) {
        mPanelPosition = value;
        Q_EMIT panelPositionChanged();
    }
}

bool PimCalendarsModel::showCard() const
{
    return mShowCard;
}

void PimCalendarsModel::setShowCard(bool show)
{
    if (show != mShowCard) {
        mShowCard = show;
        Q_EMIT showCardChanged();
    }
}

bool PimCalendarsModel::muteRecurring() const
{
    return mMuteRecurring;
}

void PimCalendarsModel::setMuteRecurring(bool mute)
{
    if (mute != mMuteRecurring) {
        mMuteRecurring = mute;
        Q_EMIT muteRecurringChanged();
    }
}

bool PimCalendarsModel::showNext() const
{
    return mShowNext;
}

void PimCalendarsModel::setShowNext(bool show)
{
    if (show != mShowNext) {
        mShowNext = show;
        Q_EMIT showNextChanged();
    }
}

QString PimCalendarsModel::dayView() const
{
    return mDayView;
}

void PimCalendarsModel::setDayView(const QString &view)
{
    const QString value = view == QLatin1String("timeline") ? QStringLiteral("timeline") : QStringLiteral("list");
    if (value != mDayView) {
        mDayView = value;
        Q_EMIT dayViewChanged();
    }
}

int PimCalendarsModel::overdueDays() const
{
    return mOverdueDays;
}

void PimCalendarsModel::setOverdueDays(int days)
{
    days = qBound(0, days, 365);
    if (days != mOverdueDays) {
        mOverdueDays = days;
        Q_EMIT overdueDaysChanged();
    }
}

PimCalendarsModel::~PimCalendarsModel() = default;

QHash<int, QByteArray> PimCalendarsModel::roleNames() const
{
    return {
        {CollectionIdRole, "collectionId"},
        {NameRole, "name"},
        {EnabledRole, "enabled"},
        {CheckedRole, "checked"},
        {IconNameRole, "iconName"},
    };
}

QVariant PimCalendarsModel::data(const QModelIndex &index, int role) const
{
    Q_ASSERT(checkIndex(index, QAbstractItemModel::CheckIndexOption::IndexIsValid));

    if (role == Qt::DisplayRole) {
        return QSortFilterProxyModel::data(index, role);
    }

    const auto &col = QSortFilterProxyModel::data(index, Akonadi::EntityTreeModel::CollectionRole).value<Akonadi::Collection>();

    if (!col.isValid()) {
        return {};
    }

    switch (role) {
    case CollectionIdRole:
        return col.id();
    case NameRole:
        return col.displayName();
    case EnabledRole: {
        const auto mts = col.contentMimeTypes();
        return mts.contains(KCalendarCore::Event::eventMimeType()) || mts.contains(KCalendarCore::Todo::todoMimeType());
    }
    case CheckedRole:
        return mEnabledCalendars.contains(col.id());
    case IconNameRole: {
        const auto attr = col.attribute<Akonadi::EntityDisplayAttribute>();
        const QString icon = attr ? attr->iconName() : QString();
        return icon;
    }
    default:
        return {};
    }
}

void PimCalendarsModel::setChecked(qint64 collectionId, bool checked)
{
    bool done = false;
    if (checked) {
        done = !mEnabledCalendars.contains(collectionId);
        mEnabledCalendars.insert(collectionId);
    } else {
        done = mEnabledCalendars.remove(collectionId);
    }
    if (done) {
        const QModelIndex idx = Akonadi::EntityTreeModel::modelIndexForCollection(this, Akonadi::Collection(collectionId));
        Q_EMIT dataChanged(idx, idx);
    }
}

void PimCalendarsModel::saveConfig()
{
    auto config = KSharedConfig::openConfig();
    auto group = config->group(QStringLiteral("PIMEventsPlugin"));
    auto savedList = group.readEntry("calendars", QList<qint64>());
    auto currentList = mEnabledCalendars.values();
    std::sort(savedList.begin(), savedList.end());
    std::sort(currentList.begin(), currentList.end());

    bool changed = false;
    if (currentList != savedList) {
        group.writeEntry("calendars", currentList);
        changed = true;
    }
    if (group.readEntry("overdueDays", 7) != mOverdueDays) {
        group.writeEntry("overdueDays", mOverdueDays);
        changed = true;
    }
    if (group.readEntry("dayView", QStringLiteral("list")) != mDayView) {
        group.writeEntry("dayView", mDayView);
        changed = true;
    }
    if (group.readEntry("muteRecurring", true) != mMuteRecurring) {
        group.writeEntry("muteRecurring", mMuteRecurring);
        changed = true;
    }
    if (group.readEntry("showNext", false) != mShowNext) {
        group.writeEntry("showNext", mShowNext);
        changed = true;
    }
    if (group.readEntry("showCard", true) != mShowCard) {
        group.writeEntry("showCard", mShowCard);
        changed = true;
    }
    if (group.readEntry("panelPosition", QStringLiteral("overlay")) != mPanelPosition) {
        group.writeEntry("panelPosition", mPanelPosition);
        changed = true;
    }
    if (group.readEntry("monthWeeks", QStringLiteral("month")) != mMonthWeeks) {
        group.writeEntry("monthWeeks", mMonthWeeks);
        changed = true;
    }
    if (group.readEntry("monthText", QStringLiteral("normal")) != mMonthText) {
        group.writeEntry("monthText", mMonthText);
        changed = true;
    }
    if (group.readEntry("dateFormat", QString()) != mDateFormat) {
        if (!mDateFormat.isEmpty() && DateFormats::sanitized(mDateFormat).isEmpty()) {
            qCWarning(PIMEVENTSPLUGIN_LOG) << "Date format" << mDateFormat << "has no day (d) or month (M): the system's format is used instead";
        }
        group.writeEntry("dateFormat", mDateFormat);
        changed = true;
    }
    if (changed) {
        config->sync();
        SettingsChangeNotifier::self()->notifySettingsChanged();
    }
}

#include "moc_pimcalendarsmodel.cpp"
