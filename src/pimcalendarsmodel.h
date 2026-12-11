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

Q_SIGNALS:
    void overdueDaysChanged();
    void dayViewChanged();
    void muteRecurringChanged();
    void showNextChanged();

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
};
