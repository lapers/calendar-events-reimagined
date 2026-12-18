/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "meetinglinks.h"

#include <QHash>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QUrl>

/// Turns what calendars put into titles, places and descriptions into text
/// the clock can show: links made clickable with short labels, HTML from
/// Google or Outlook reduced to a safe subset (no images, no styles), and
/// Google's "Join with Google Meet" invitation block taken out and read.
namespace DescriptionText
{
/// What Google puts between its "-::~:~::~…::-" lines. Some servers break
/// this block every 75 characters, even inside links, so it is read with
/// fixed patterns instead of as text.
struct GoogleInvite {
    QString meetUrl; // https://meet.google.com/abc-defg-hij
    QString phoneUrl; // https://tel.meet/abc-defg-hij?pin=…
};

/// Removes Google's invitation block from @p text; what it held goes to
/// @p invite (if given). Text outside the block is kept as it is.
inline QString stripGoogleInvite(const QString &text, GoogleInvite *invite = nullptr)
{
    static const QRegularExpression block(QStringLiteral(R"re(-::~[~:\s]*::-(.*?)-::~[~:\s]*::-)re"), QRegularExpression::DotMatchesEverythingOption);
    const auto match = block.match(text);
    if (!match.hasMatch()) {
        return text;
    }
    if (invite) {
        QString joined = match.captured(1);
        joined.remove(QLatin1Char('\n')).remove(QLatin1Char('\r'));
        static const QRegularExpression meet(QStringLiteral(R"re((?:https://)?meet\.google\.com/([a-z]{3}-[a-z]{4}-[a-z]{3}))re"));
        static const QRegularExpression phone(QStringLiteral(R"re(https://tel\.meet/([a-z]{3}-[a-z]{4}-[a-z]{3})(\?pin=\d+(?:&hs=\d+)?)?)re"));
        const auto m = meet.match(joined);
        if (m.hasMatch()) {
            invite->meetUrl = QStringLiteral("https://meet.google.com/") + m.captured(1);
        }
        const auto p = phone.match(joined);
        if (p.hasMatch()) {
            invite->phoneUrl = p.captured(0);
        }
    }
    QString rest = text;
    rest.remove(match.capturedStart(0), match.capturedLength(0));
    return rest.trimmed();
}

/// Whether @p text is HTML (Google and Outlook send formatted descriptions
/// as HTML without saying so).
inline bool looksLikeHtml(const QString &text)
{
    static const QRegularExpression tag(QStringLiteral(R"re(<(a\s|br\s*/?>|p[\s>]|div[\s>]|b>|i>|u>|strong>|em>|span[\s>]|ul>|ol>|li>|html|body))re"),
                                        QRegularExpression::CaseInsensitiveOption);
    return tag.match(text).hasMatch();
}

inline QString escape(const QString &text)
{
    return text.toHtmlEscaped();
}

/// A short label for a link: no scheme, no "www.", the path decoded, the
/// middle left out when long ("medpublish.com.ua/?keywords=Атлас…").
inline QString linkLabel(const QString &url, int maxLength = 48)
{
    const QUrl parsed(MeetingLinks::unwrap(url));
    QString host = parsed.host();
    if (host.startsWith(QLatin1String("www."))) {
        host = host.mid(4);
    }
    QString path = parsed.path(QUrl::FullyDecoded);
    if (path == QLatin1String("/")) {
        path.clear();
    }
    QString label = host + path;
    if (parsed.hasQuery() && path.isEmpty()) {
        label += QLatin1Char('?') + parsed.query(QUrl::FullyDecoded);
    }
    if (host.isEmpty()) {
        label = url;
    }
    if (label.size() > maxLength) {
        const int tail = maxLength / 3;
        label = label.left(maxLength - tail - 1) + QStringLiteral("…") + label.right(tail);
    }
    return label;
}

inline QString anchor(const QString &url, const QString &label)
{
    return QStringLiteral("<a href=\"") + url.toHtmlEscaped() + QStringLiteral("\">") + escape(label) + QStringLiteral("</a>");
}

/// Plain text to StyledText: escaped, links and e-mail addresses
/// clickable with short labels, Outlook's "Click here<https://…>" turned
/// into a link on "Click here", lines of underscores (Teams, Outlook)
/// dropped, newlines kept.
inline QString plainToHtml(const QString &text)
{
    static const QRegularExpression link(QStringLiteral(R"re((?:https?://|www\.)[^\s<>"]+|(?<![\w.+-])[\w.+-]+@[\w-]+(?:\.[\w-]+)*\.[A-Za-z]{2,})re"),
                                         QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression rule(QStringLiteral(R"re(^[ \t]*[_\-=]{10,}[ \t]*$)re"), QRegularExpression::MultilineOption);
    static const QRegularExpression manyBreaks(QStringLiteral(R"re(\n{3,})re"));
    QString source = text;
    source.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    source.remove(rule);
    source.replace(manyBreaks, QStringLiteral("\n\n"));
    source = source.trimmed();

    QString out;
    int pos = 0;
    auto it = link.globalMatch(source);
    while (it.hasNext()) {
        const auto m = it.next();
        int start = m.capturedStart(0);
        QString url = m.captured(0);
        // Trailing punctuation belongs to the sentence; a ")" only when the
        // link has no "(" of its own.
        while (!url.isEmpty()) {
            const QChar last = url.back();
            if (QStringLiteral(".,;:!?'").contains(last) || (last == QLatin1Char(')') && url.count(QLatin1Char('(')) < url.count(QLatin1Char(')')))) {
                url.chop(1);
            } else {
                break;
            }
        }
        const int end = start + url.size();
        const bool email = !url.contains(QLatin1String("://")) && !url.startsWith(QLatin1String("www."), Qt::CaseInsensitive);
        const QString target = email ? QStringLiteral("mailto:") + url
            : url.startsWith(QLatin1String("www."), Qt::CaseInsensitive) ? QStringLiteral("https://") + url
                                                                          : MeetingLinks::unwrap(url);
        QString label = email ? url : linkLabel(target);
        int textEnd = start;
        int next = end;
        // Outlook's "Click here<https://…>": the text before the brackets,
        // back to the line start or a "|", becomes the link.
        if (!email && start > pos && source.at(start - 1) == QLatin1Char('<') && end < source.size() && source.at(end) == QLatin1Char('>')) {
            next = end + 1;
            const int bracket = start - 1;
            int labelStart = pos;
            if (bracket > 0) {
                labelStart = qMax(labelStart, source.lastIndexOf(QLatin1Char('\n'), bracket - 1) + 1);
                labelStart = qMax(labelStart, source.lastIndexOf(QLatin1Char('|'), bracket - 1) + 1);
            }
            const QString before = source.mid(labelStart, bracket - labelStart);
            const QString trimmed = before.trimmed();
            // "Notes: <https://…>" has no label of its own.
            if (trimmed.isEmpty() || before.back().isSpace()) {
                textEnd = bracket;
            } else {
                textEnd = labelStart + before.indexOf(trimmed.front());
                label = trimmed;
            }
        }
        out += escape(source.mid(pos, textEnd - pos));
        out += anchor(target, label);
        pos = next;
    }
    out += escape(source.mid(pos));
    out.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    return out;
}

inline QString decodeEntities(const QString &text)
{
    static const QHash<QString, QString> named{
        {QStringLiteral("amp"), QStringLiteral("&")},
        {QStringLiteral("lt"), QStringLiteral("<")},
        {QStringLiteral("gt"), QStringLiteral(">")},
        {QStringLiteral("quot"), QStringLiteral("\"")},
        {QStringLiteral("apos"), QStringLiteral("'")},
        {QStringLiteral("nbsp"), QStringLiteral(" ")},
    };
    static const QRegularExpression entity(QStringLiteral(R"re(&(#x[0-9a-fA-F]+|#\d+|[a-zA-Z]+);)re"));
    QString out;
    int pos = 0;
    auto it = entity.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        out += text.mid(pos, m.capturedStart(0) - pos);
        const QString name = m.captured(1);
        if (name.startsWith(QLatin1String("#x"))) {
            out += QChar(char16_t(name.mid(2).toUInt(nullptr, 16)));
        } else if (name.startsWith(QLatin1Char('#'))) {
            out += QChar(char16_t(name.mid(1).toUInt()));
        } else {
            out += named.value(name.toLower(), m.captured(0));
        }
        pos = m.capturedEnd(0);
    }
    return out + text.mid(pos);
}

/// HTML from a calendar to a safe StyledText subset: bold, italic,
/// underline, line breaks, list items as "• ", and links to http(s),
/// mailto and tel. Everything else (images, styles, scripts, tables) is
/// dropped; the text inside plain tags is kept. Bare links in the text are
/// made clickable too. With @p plain, the same text without any markup
/// (for editing).
inline QString htmlToStyled(const QString &html, bool plain = false)
{
    static const QRegularExpression token(QStringLiteral(R"re(<(/?)([a-zA-Z][a-zA-Z0-9]*)([^>]*)>|<!--.*?-->)re"), QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression hrefPattern(QStringLiteral(R"re(href\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s>]+)))re"), QRegularExpression::CaseInsensitiveOption);
    QString out;
    QString pendingText;
    int skipDepth = 0; // inside <script>, <style>, <head>
    bool inLink = false;

    auto flushText = [&]() {
        QString t = decodeEntities(pendingText);
        pendingText.clear();
        t.replace(QRegularExpression(QStringLiteral(R"re(\s+)re")), QStringLiteral(" "));
        if (plain || inLink) {
            out += plain ? t : escape(t);
        } else {
            out += plainToHtml(t).replace(QStringLiteral("<br>"), QStringLiteral(" "));
            // plainToHtml trims; keep the space before the next tag.
            if (t.endsWith(QLatin1Char(' '))) {
                out += QLatin1Char(' ');
            }
        }
    };
    auto newline = [&]() {
        const QString br = plain ? QStringLiteral("\n") : QStringLiteral("<br>");
        if (!out.isEmpty() && !out.endsWith(br)) {
            out += br;
        }
    };

    int pos = 0;
    auto it = token.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        if (skipDepth == 0) {
            pendingText += html.mid(pos, m.capturedStart(0) - pos);
        }
        pos = m.capturedEnd(0);
        if (m.captured(2).isEmpty()) {
            continue; // comment
        }
        const bool closing = !m.captured(1).isEmpty();
        const QString tag = m.captured(2).toLower();
        if (tag == QLatin1String("script") || tag == QLatin1String("style") || tag == QLatin1String("head") || tag == QLatin1String("title")) {
            skipDepth = qMax(0, skipDepth + (closing ? -1 : 1));
            continue;
        }
        if (skipDepth > 0) {
            continue;
        }
        if (!pendingText.isEmpty()) {
            if (!out.isEmpty() && pendingText.front().isSpace() && !out.endsWith(QLatin1Char(' ')) && !out.endsWith(QLatin1String("<br>"))) {
                out += QLatin1Char(' ');
            }
            flushText();
        }
        if (tag == QLatin1String("br")) {
            out += plain ? QStringLiteral("\n") : QStringLiteral("<br>");
        } else if (tag == QLatin1String("p") || tag == QLatin1String("div") || tag == QLatin1String("tr") || tag == QLatin1String("ul") || tag == QLatin1String("ol")
                   || tag == QLatin1String("h1") || tag == QLatin1String("h2") || tag == QLatin1String("h3")) {
            newline();
        } else if (tag == QLatin1String("li")) {
            if (!closing) {
                if (!out.isEmpty() && !out.endsWith(plain ? QStringLiteral("\n") : QStringLiteral("<br>"))) {
                    out += plain ? QStringLiteral("\n") : QStringLiteral("<br>");
                }
                out += QStringLiteral("• ");
            }
        } else if (!plain && (tag == QLatin1String("b") || tag == QLatin1String("strong"))) {
            out += closing ? QStringLiteral("</b>") : QStringLiteral("<b>");
        } else if (!plain && (tag == QLatin1String("i") || tag == QLatin1String("em"))) {
            out += closing ? QStringLiteral("</i>") : QStringLiteral("<i>");
        } else if (!plain && tag == QLatin1String("u")) {
            out += closing ? QStringLiteral("</u>") : QStringLiteral("<u>");
        } else if (tag == QLatin1String("a")) {
            if (closing) {
                if (inLink && !plain) {
                    out += QStringLiteral("</a>");
                }
                inLink = false;
            } else {
                const auto h = hrefPattern.match(m.captured(3));
                QString href = decodeEntities(h.captured(1) + h.captured(2) + h.captured(3)).trimmed();
                href = MeetingLinks::unwrap(href);
                const QString scheme = QUrl(href).scheme().toLower();
                if (scheme == QLatin1String("http") || scheme == QLatin1String("https") || scheme == QLatin1String("mailto") || scheme == QLatin1String("tel")) {
                    if (!plain) {
                        out += QStringLiteral("<a href=\"") + href.toHtmlEscaped() + QStringLiteral("\">");
                    }
                    inLink = true;
                }
            }
        }
    }
    if (skipDepth == 0) {
        pendingText += html.mid(pos);
    }
    if (!pendingText.isEmpty()) {
        flushText();
    }
    if (inLink && !plain) {
        out += QStringLiteral("</a>");
    }
    const QString br = plain ? QStringLiteral("\n") : QStringLiteral("<br>");
    while (out.startsWith(br)) {
        out.remove(0, br.size());
    }
    while (out.endsWith(br)) {
        out.chop(br.size());
    }
    return out.trimmed();
}

/// A description as the clock shows it. @p rich: the calendar marked it as
/// HTML (it is also treated as HTML when it looks like HTML).
inline QString toStyled(const QString &text, bool rich = false)
{
    return rich || looksLikeHtml(text) ? htmlToStyled(text) : plainToHtml(text);
}

/// The text to edit: HTML reduced to plain text, plain text as it is.
inline QString toEditable(const QString &text, bool rich = false)
{
    return rich || looksLikeHtml(text) ? htmlToStyled(text, true) : text;
}
}
