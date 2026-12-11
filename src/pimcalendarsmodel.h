/*
 * SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */

#pragma once

#include <QSet>
#include <QSortFilterProxyModel>

namespace Akonadi
{
class EntityTreeModel;
}

class PimCalendarsModel : public QSortFilterProxyModel
{
    Q_OBJECT
    /// Days an open task stays on today's list after its due date (0 = off).
    Q_PROPERTY(int overdueDays READ overdueDays WRITE setOverdueDays NOTIFY overdueDaysChanged)
    /// How the clock's day panel opens: "list" or "timeline".
    Q_PROPERTY(QString dayView READ dayView WRITE setDayView NOTIFY dayViewChanged)
    /// Dim recurring meetings in the month cells so one-off entries stand out.
    Q_PROPERTY(bool muteRecurring READ muteRecurring WRITE setMuteRecurring NOTIFY muteRecurringChanged)
    /// Show "Next: … · N tasks open" at the top of today's day panel.
    Q_PROPERTY(bool showNext READ showNext WRITE setShowNext NOTIFY showNextChanged)
    /// A click on an entry in the month opens a card next to it (otherwise
    /// the day panel with the entry unfolded).
    Q_PROPERTY(bool showCard READ showCard WRITE setShowCard NOTIFY showCardChanged)
    /// Where the day panel sits: "overlay" (over the month, opened by a
    /// click on a day) or "left" (a column left of the month, always shown).
    Q_PROPERTY(QString panelPosition READ panelPosition WRITE setPanelPosition NOTIFY panelPositionChanged)
    /// How many weeks the month shows: "month" (only the weeks the month
    /// uses, 4 to 6) or "six" (always 6, like the stock clock).
    Q_PROPERTY(QString monthWeeks READ monthWeeks WRITE setMonthWeeks NOTIFY monthWeeksChanged)
public:
    enum Roles {
        CollectionIdRole = Qt::UserRole + 1,
        NameRole,
        EnabledRole,
        CheckedRole,
        IconNameRole,
    };

    explicit PimCalendarsModel(QObject *parent = nullptr);
    ~PimCalendarsModel() override;

    QHash<int, QByteArray> roleNames() const override;
    QVariant data(const QModelIndex &index, int role) const override;

    [[nodiscard]] int overdueDays() const;
    void setOverdueDays(int days);
    [[nodiscard]] QString dayView() const;
    void setDayView(const QString &view);
    [[nodiscard]] bool muteRecurring() const;
    void setMuteRecurring(bool mute);
    [[nodiscard]] bool showNext() const;
    void setShowNext(bool show);
    [[nodiscard]] bool showCard() const;
    void setShowCard(bool show);
    [[nodiscard]] QString panelPosition() const;
    void setPanelPosition(const QString &position);
    [[nodiscard]] QString monthWeeks() const;
    void setMonthWeeks(const QString &weeks);

Q_SIGNALS:
    void overdueDaysChanged();
    void dayViewChanged();
    void muteRecurringChanged();
    void showNextChanged();
    void showCardChanged();
    void panelPositionChanged();
    void monthWeeksChanged();

public Q_SLOTS:
    void setChecked(qint64 collectionId, bool checked);
    void saveConfig();

private:
    Akonadi::EntityTreeModel *mEtm = nullptr;
    QSet<qint64> mEnabledCalendars;
    int mOverdueDays = 7;
    QString mDayView = QStringLiteral("list");
    bool mMuteRecurring = true;
    bool mShowNext = false;
    bool mShowCard = true;
    QString mPanelPosition = QStringLiteral("overlay");
    QString mMonthWeeks = QStringLiteral("month");
};
