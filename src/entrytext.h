/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "descriptiontext.h"
#include "meetinglinks.h"

#include <KCalendarCore/Attachment>
#include <KCalendarCore/Conference>
#include <KCalendarCore/Incidence>

#include <QVariantList>
#include <QVariantMap>

/// Everything the clock shows as text and links for one entry: the
/// meeting to join (wherever the calendar keeps it), the description, place
/// and title ready to show, the entry's own link and its attachments.
namespace EntryText
{
struct Text {
    QString joinUrl;
    QString joinService;
    QString phoneUrl; // dial-in numbers (Google Meet)
    QString titleHtml; // empty when the title has no link
    QString locationHtml;
    QString descriptionHtml; // empty when there is nothing left to show
    bool descriptionIsJoinLink = false; // nothing but the meeting link
    QString descriptionEdit; // what the editor starts with
    QString linkHtml; // the entry's URL, when it is not the meeting itself
    QVariantList attachments; // {label, url}
};

/// Where calendars keep the meeting link, most specific first: Google
/// (through Akonadi) in X-KDE-LIBKGAPI-EventHangoutLink, RFC 7986
/// CONFERENCE, Google's and Microsoft's own X- properties, then place,
/// URL and description.
inline QStringList meetingSources(const KCalendarCore::Incidence::Ptr &incidence, const QString &inviteMeetUrl, const QString &description)
{
    QStringList sources;
    sources << incidence->customProperty("LIBKGAPI", "EventHangoutLink");
    const auto conferences = incidence->conferences();
    for (const auto &conference : conferences) {
        sources << conference.uri().toString();
    }
    sources << incidence->nonKDECustomProperty("X-GOOGLE-CONFERENCE") << incidence->nonKDECustomProperty("X-MICROSOFT-SKYPETEAMSMEETINGURL")
            << incidence->nonKDECustomProperty("X-MICROSOFT-ONLINEMEETINGEXTERNALLINK") << incidence->nonKDECustomProperty("X-MICROSOFT-ONLINEMEETINGCONFLINK");
    sources << incidence->location() << incidence->url().toString() << inviteMeetUrl << description;
    // Any other property a client may have used.
    const auto custom = incidence->customProperties();
    for (auto it = custom.cbegin(); it != custom.cend(); ++it) {
        sources << it.value();
    }
    return sources;
}

inline Text fromIncidence(const KCalendarCore::Incidence::Ptr &incidence)
{
    Text t;
    DescriptionText::GoogleInvite invite;
    const QString description = DescriptionText::stripGoogleInvite(incidence->description(), &invite);
    const bool rich = incidence->descriptionIsRich();

    const auto meeting = MeetingLinks::find(meetingSources(incidence, invite.meetUrl, description));
    t.joinUrl = meeting.url;
    t.joinService = meeting.service;
    t.phoneUrl = invite.phoneUrl;

    // A description that is only the meeting link says nothing the Join
    // button does not; the card leaves it out.
    const QString plainDescription = DescriptionText::toEditable(description, rich).trimmed();
    if (!plainDescription.isEmpty()) {
        t.descriptionHtml = DescriptionText::toStyled(description, rich);
        t.descriptionIsJoinLink = !t.joinUrl.isEmpty() && MeetingLinks::unwrap(plainDescription) == t.joinUrl;
    }
    // The editor shows what is kept: Google's invitation block stays in the
    // saved text unless the person removes it, so it is edited as stored.
    t.descriptionEdit = DescriptionText::toEditable(incidence->description(), rich);

    t.locationHtml = DescriptionText::plainToHtml(incidence->location());
    const QString title = incidence->summary();
    static const QRegularExpression hasLink(QStringLiteral(R"re((?:https?://|www\.)\S)re"), QRegularExpression::CaseInsensitiveOption);
    if (hasLink.match(title).hasMatch()) {
        t.titleHtml = DescriptionText::plainToHtml(title);
    }

    const QString url = incidence->url().toString();
    if (!url.isEmpty() && MeetingLinks::unwrap(url) != t.joinUrl) {
        t.linkHtml = DescriptionText::anchor(url, DescriptionText::linkLabel(url));
    }

    const auto attachments = incidence->attachments();
    for (const auto &a : attachments) {
        if (!a.isUri() || a.uri().isEmpty()) {
            continue; // files stored inside the entry are not offered yet
        }
        QString label = a.label();
        if (label.isEmpty()) {
            label = DescriptionText::linkLabel(a.uri(), 40);
        }
        t.attachments << QVariantMap{{QStringLiteral("label"), label}, {QStringLiteral("url"), a.uri()}};
    }
    return t;
}
}
