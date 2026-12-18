/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QLocale>
#include <QRegularExpression>
#include <QString>

/**
 * How the clock popup writes a short date ("17 Dec", "12/17", …), set by
 * [PIMEventsPlugin] dateFormat: empty for the system's own short format, or
 * a Qt date format ("d MMM", "dd.MM", "yyyy-MM-dd", or the person's own).
 */
namespace DateFormats
{
/// A format without its year and the separator next to it: "yyyy-MM-dd"
/// gives "MM-dd", "dd.MM.yy" "dd.MM", "MMM d, yyyy" "MMM d".
inline QString withoutYear(const QString &format)
{
    static const QRegularExpression year(QStringLiteral("^y+[^dMy']*|[^dMy']*y+"));
    QString f = format;
    f.remove(year);
    return f.trimmed();
}

/// The system's short date format without its year ("M/d", "dd.MM").
inline QString systemWithoutYear(const QLocale &locale)
{
    return withoutYear(locale.dateFormat(QLocale::ShortFormat));
}

/// A setting the clock can use: has a day and a month, at most 40 characters.
/// Anything else (a typo in a custom format) falls back to the system's.
inline QString sanitized(const QString &setting)
{
    const QString s = setting.trimmed();
    if (s.isEmpty() || s.size() > 40 || !s.contains(QLatin1Char('d')) || !s.contains(QLatin1Char('M'))) {
        return QString();
    }
    return s;
}

/// The format for a date of this year, and for one of another year. The
/// year is written only when it is not the current one (the owner,
/// 2026-12-17), so a format with a year loses it for this year's dates,
/// and one without gets it, in the way that suits the format.
inline QString shortFormat(const QString &setting, const QLocale &locale, bool otherYear)
{
    const QString s = sanitized(setting);
    if (s.isEmpty()) {
        return otherYear ? locale.dateFormat(QLocale::ShortFormat) : systemWithoutYear(locale);
    }
    if (!otherYear) {
        return withoutYear(s);
    }
    if (s.contains(QLatin1Char('y'))) {
        return s;
    }
    if (s == QLatin1String("dd.MM") || s == QLatin1String("dd/MM") || s == QLatin1String("MM/dd")) {
        return s + s.at(2) + QStringLiteral("yyyy");
    }
    if (s.startsWith(QLatin1String("MMM"))) {
        return s + QStringLiteral(", yyyy");
    }
    return s + QStringLiteral(" yyyy");
}

/// Whether the month comes before the day, so long dates follow the same
/// order ("Thursday, December 17" rather than "Thursday, 17 December").
inline bool monthFirst(const QString &setting, const QLocale &locale)
{
    const QString s = sanitized(setting).isEmpty() ? locale.dateFormat(QLocale::ShortFormat) : sanitized(setting);
    return s.indexOf(QLatin1Char('M')) < s.indexOf(QLatin1Char('d'));
}

/// Long date with the weekday, in the order of the setting; the year only
/// for a date of another year.
inline QString longFormat(const QString &setting, const QLocale &locale, bool abbreviated, bool otherYear = false)
{
    const bool mf = monthFirst(setting, locale);
    const QString format = abbreviated ? (mf ? QStringLiteral("ddd, MMM d") : QStringLiteral("ddd, d MMM"))
                                       : (mf ? QStringLiteral("dddd, MMMM d") : QStringLiteral("dddd, d MMMM"));
    if (!otherYear) {
        return format;
    }
    return format + (mf ? QStringLiteral(", yyyy") : QStringLiteral(" yyyy"));
}
}
