/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <KCalendarCore/Incidence>
#include <KCalendarCore/Todo>

namespace IncidenceFlags
{
/// Cancelled event or occurrence. Google keeps STATUS:CONFIRMED on the
/// exception of a cancelled occurrence and only prefixes the title in the
/// organiser's language, so the title is checked as well.
inline const QStringList &cancelledPrefixes()
{
    static const QStringList prefixes = {
        QStringLiteral("скасовано:"),
        QStringLiteral("canceled:"),
        QStringLiteral("cancelled:"),
        QStringLiteral("отменено:"),
        QStringLiteral("abgesagt:"),
        QStringLiteral("odwołane:"),
        QStringLiteral("zrušeno:"),
    };
    return prefixes;
}

inline bool isCancelled(const KCalendarCore::Incidence::Ptr &incidence)
{
    if (incidence->status() == KCalendarCore::Incidence::StatusCanceled) {
        return true;
    }
    const QString summary = incidence->summary().trimmed();
    for (const QString &prefix : cancelledPrefixes()) {
        if (summary.startsWith(prefix, Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

/// Title without the "cancelled" prefix: the clock strikes cancelled
/// entries through, which says the same (owner's decision, 2026-12-08).
inline QString titleWithoutCancelledPrefix(const QString &summary)
{
    const QString trimmed = summary.trimmed();
    for (const QString &prefix : cancelledPrefixes()) {
        if (trimmed.startsWith(prefix, Qt::CaseInsensitive)) {
            return trimmed.mid(prefix.size()).trimmed();
        }
    }
    return summary;
}

inline bool isCompletedTodo(const KCalendarCore::Incidence::Ptr &incidence)
{
    if (incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return false;
    }
    return incidence.staticCast<KCalendarCore::Todo>()->isCompleted();
}
}
