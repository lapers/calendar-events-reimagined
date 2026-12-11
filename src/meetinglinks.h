/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QRegularExpression>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

/// Finds the online-meeting link of an event (Teams, Meet, Zoom, …) in its
/// location, description or URL, so the clock can offer a Join button.
namespace MeetingLinks
{
struct Link {
    QString url;
    QString service; // "Microsoft Teams", "Google Meet", … empty if none
};

/// Google Calendar wraps links as https://www.google.com/url?q=<target>&…
inline QString unwrap(const QString &url)
{
    const QUrl parsed(url);
    if (parsed.host().endsWith(QLatin1String("google.com")) && parsed.path() == QLatin1String("/url")) {
        const QString target = QUrlQuery(parsed).queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded);
        if (target.startsWith(QLatin1String("http"))) {
            return target;
        }
    }
    return url;
}

inline QString serviceOf(const QString &url)
{
    const QString host = QUrl(url).host().toLower();
    if (host.endsWith(QLatin1String("teams.microsoft.com")) || host.endsWith(QLatin1String("teams.live.com"))) {
        return QStringLiteral("Microsoft Teams");
    }
    if (host == QLatin1String("meet.google.com")) {
        return QStringLiteral("Google Meet");
    }
    if (host.endsWith(QLatin1String("zoom.us"))) {
        return QStringLiteral("Zoom");
    }
    if (host.contains(QLatin1String("jitsi")) || host == QLatin1String("meet.jit.si")) {
        return QStringLiteral("Jitsi");
    }
    if (host.endsWith(QLatin1String("webex.com"))) {
        return QStringLiteral("Webex");
    }
    if (host.endsWith(QLatin1String("whereby.com"))) {
        return QStringLiteral("Whereby");
    }
    return {};
}

/// The first meeting link found in @p texts, in order.
inline Link find(const QStringList &texts)
{
    static const QRegularExpression urlPattern(QStringLiteral(R"(https?://[^\s<>"'\]]+)"));
    for (const QString &text : texts) {
        auto it = urlPattern.globalMatch(text);
        while (it.hasNext()) {
            QString url = it.next().captured(0);
            while (!url.isEmpty() && QStringLiteral(").,;>").contains(url.back())) {
                url.chop(1);
            }
            url = unwrap(url);
            const QString service = serviceOf(url);
            if (!service.isEmpty()) {
                return {url, service};
            }
        }
    }
    return {};
}
}
