/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QDate>
#include <QRegularExpression>
#include <QString>
#include <QTime>

/// Reads a line typed into the quick-add field of the day panel: a title
/// with an optional time ("14:30", "14.30", "9am", "2:30 pm", "at 9", "о 9")
/// and an optional day word ("today", "tomorrow", "сьогодні", "завтра",
/// "післязавтра"). What is recognised is taken out of the title. The field
/// shows the result before Enter, so a number that was not meant as a time
/// is seen before it is saved.
namespace QuickAdd
{
struct Parsed {
    QString title;
    QDate date;
    QTime time; ///< Invalid when no time was given.
};

namespace detail
{
inline QString squeeze(QString s)
{
    s.replace(QRegularExpression(QStringLiteral(R"(\s{2,})")), QStringLiteral(" "));
    s = s.trimmed();
    // A connecting word or comma left at the end ("Call at", "Звіт,").
    static const QRegularExpression tail(QStringLiteral(R"re((?:[\s,;–—-]+|\s+(?:at|on|о|об|на))+$)re"), QRegularExpression::CaseInsensitiveOption);
    s.remove(tail);
    static const QRegularExpression head(QStringLiteral(R"re(^[\s,;:–—-]+)re"));
    s.remove(head);
    return s.trimmed();
}
} // namespace detail

inline Parsed parse(const QString &text, QDate day)
{
    Parsed out;
    out.date = day;
    QString rest = text;

    // Day words. Longer words first, so "післязавтра" is not read as "завтра".
    struct DayWord {
        const char *pattern;
        int offset;
    };
    static const DayWord dayWords[] = {
        {R"re((?<!\w)(?:day after tomorrow|післязавтра)(?!\w))re", 2},
        {R"re((?<!\w)(?:tomorrow|завтра)(?!\w))re", 1},
        {R"re((?<!\w)(?:today|сьогодні)(?!\w))re", 0},
    };
    for (const auto &word : dayWords) {
        const QRegularExpression re(QString::fromUtf8(word.pattern), QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
        const auto m = re.match(rest);
        if (m.hasMatch()) {
            out.date = QDate::currentDate().addDays(word.offset);
            rest.remove(m.capturedStart(), m.capturedLength());
            break;
        }
    }

    // Times: "14:30", "14.30", "2:30 pm", "9am", "at 9", "о 9", "об 11".
    static const QRegularExpression clock(QStringLiteral(R"re((?<![\w.:])(?:(?:at|о|об)\s+)?(\d{1,2})[:.](\d{2})(?:\s*(am|pm))?(?![\w.:]))re"),
                                          QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression ampm(QStringLiteral(R"re((?<![\w.:])(?:at\s+)?(\d{1,2})\s*(am|pm)(?!\w))re"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression atHour(QStringLiteral(R"re((?<!\w)(?:at|о|об)\s+(\d{1,2})(?![\w.:]))re"),
                                           QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    auto hourOf = [](int h, const QString &suffix) {
        if (suffix.compare(QLatin1String("pm"), Qt::CaseInsensitive) == 0 && h < 12) {
            return h + 12;
        }
        if (suffix.compare(QLatin1String("am"), Qt::CaseInsensitive) == 0 && h == 12) {
            return 0;
        }
        return h;
    };
    if (const auto m = clock.match(rest); m.hasMatch()) {
        const int h = hourOf(m.captured(1).toInt(), m.captured(3));
        const int min = m.captured(2).toInt();
        if (h <= 23 && min <= 59 && (m.captured(3).isEmpty() || m.captured(1).toInt() <= 12)) {
            out.time = QTime(h, min);
            rest.remove(m.capturedStart(), m.capturedLength());
        }
    } else if (const auto m = ampm.match(rest); m.hasMatch()) {
        const int raw = m.captured(1).toInt();
        if (raw >= 1 && raw <= 12) {
            out.time = QTime(hourOf(raw, m.captured(2)), 0);
            rest.remove(m.capturedStart(), m.capturedLength());
        }
    } else if (const auto m = atHour.match(rest); m.hasMatch()) {
        const int h = m.captured(1).toInt();
        if (h <= 23) {
            out.time = QTime(h, 0);
            rest.remove(m.capturedStart(), m.capturedLength());
        }
    }

    out.title = detail::squeeze(rest);
    return out;
}
} // namespace QuickAdd
