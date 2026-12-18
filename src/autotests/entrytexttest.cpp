/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "entrytexttest.h"
#include "../entrytext.h"

#include <KCalendarCore/Event>
#include <KCalendarCore/ICalFormat>
#include <KCalendarCore/MemoryCalendar>

#include <QTest>

QTEST_GUILESS_MAIN(EntryTextTest)

namespace
{
// One VEVENT from @p lines (properties between BEGIN:VEVENT and END:VEVENT).
KCalendarCore::Incidence::Ptr eventFrom(const QString &lines)
{
    const QString ics = QStringLiteral(
                            "BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//test//EN\r\nBEGIN:VEVENT\r\nUID:test-1\r\nDTSTART:20261215T120000Z\r\n"
                            "DTEND:20261215T130000Z\r\nSUMMARY:Test\r\n")
        + lines + QStringLiteral("END:VEVENT\r\nEND:VCALENDAR\r\n");
    KCalendarCore::MemoryCalendar::Ptr calendar(new KCalendarCore::MemoryCalendar(QTimeZone::utc()));
    KCalendarCore::ICalFormat format;
    if (!format.fromString(calendar, ics)) {
        return {};
    }
    const auto incidences = calendar->incidences();
    return incidences.isEmpty() ? KCalendarCore::Incidence::Ptr() : incidences.first();
}
}

void EntryTextTest::testJoinSources_data()
{
    QTest::addColumn<QString>("lines");
    QTest::addColumn<QString>("url");
    QTest::addColumn<QString>("service");

    // Google Calendar through Akonadi's Google resource.
    QTest::newRow("kgapi hangout link") << QStringLiteral("X-KDE-LIBKGAPI-EventHangoutLink:https://meet.google.com/abc-defg-hij\r\n")
                                        << QStringLiteral("https://meet.google.com/abc-defg-hij") << QStringLiteral("Google Meet");
    // Google's own iCalendar export.
    QTest::newRow("x-google-conference") << QStringLiteral("X-GOOGLE-CONFERENCE:https://meet.google.com/xyz-abcd-efg\r\n")
                                         << QStringLiteral("https://meet.google.com/xyz-abcd-efg") << QStringLiteral("Google Meet");
    // RFC 7986.
    QTest::newRow("conference property") << QStringLiteral("CONFERENCE;VALUE=URI;FEATURE=VIDEO:https://example.zoom.us/j/123456789\r\n")
                                         << QStringLiteral("https://example.zoom.us/j/123456789") << QStringLiteral("Zoom");
    QTest::newRow("microsoft property") << QStringLiteral("X-MICROSOFT-SKYPETEAMSMEETINGURL:https://teams.microsoft.com/l/meetup-join/19%3ameeting_A%40thread.v2/0\r\n")
                                        << QStringLiteral("https://teams.microsoft.com/l/meetup-join/19%3ameeting_A%40thread.v2/0")
                                        << QStringLiteral("Microsoft Teams");
    QTest::newRow("place") << QStringLiteral("LOCATION:https://meet.jit.si/TeamRoom\r\n") << QStringLiteral("https://meet.jit.si/TeamRoom")
                           << QStringLiteral("Jitsi");
    QTest::newRow("url property") << QStringLiteral("URL:https://whereby.com/team-room\r\n") << QStringLiteral("https://whereby.com/team-room")
                                  << QStringLiteral("Whereby");
    QTest::newRow("description") << QStringLiteral("DESCRIPTION:Call: https://example.webex.com/meet/team.\r\n")
                                 << QStringLiteral("https://example.webex.com/meet/team") << QStringLiteral("Webex");
    QTest::newRow("none") << QStringLiteral("DESCRIPTION:Bring the slides\r\n") << QString() << QString();
}

void EntryTextTest::testJoinSources()
{
    QFETCH(QString, lines);
    QFETCH(QString, url);
    QFETCH(QString, service);
    const auto incidence = eventFrom(lines);
    QVERIFY(incidence);
    const auto text = EntryText::fromIncidence(incidence);
    QCOMPARE(text.joinUrl, url);
    QCOMPARE(text.joinService, service);
}

void EntryTextTest::testGoogleInviteBlock()
{
    // As some servers store it: the block broken every few characters,
    // even inside the links; the person's own text before it.
    const QString description = QStringLiteral(
        "Bring the numbers.\n\n-::~:~::~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~\n:~:~:~:~:~:~:~:~::~:~::-\n"
        "Join with Google Meet: https://meet.google.com/ab\nc-defg-hij\nOr dial: (US) +1 555-0100 PIN: 123 456#\n"
        "More phone numb\ners: https://tel.meet/abc-defg-hij?pin=12345\n6&hs=7\n\nLearn more abo\nut Meet at: https://support.google.com/a/users/answer/9282720\n\n"
        "Please do \nnot edit this section.\n-::~:~::~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~:~\n:~:~:~:~:~:~:~:~:~:~:~:~:~:~::~:~::-");
    const auto incidence = eventFrom(QString());
    QVERIFY(incidence);
    incidence->setDescription(description, false);
    const auto text = EntryText::fromIncidence(incidence);
    QCOMPARE(text.joinUrl, QStringLiteral("https://meet.google.com/abc-defg-hij"));
    QCOMPARE(text.joinService, QStringLiteral("Google Meet"));
    QCOMPARE(text.phoneUrl, QStringLiteral("https://tel.meet/abc-defg-hij?pin=123456&hs=7"));
    QCOMPARE(text.descriptionHtml, QStringLiteral("Bring the numbers."));
    // The editor keeps what is stored.
    QCOMPARE(text.descriptionEdit, description);

    // Only the block: nothing left to show.
    const QString onlyBlock = description.mid(description.indexOf(QStringLiteral("-::~")));
    incidence->setDescription(onlyBlock, false);
    QVERIFY(EntryText::fromIncidence(incidence).descriptionHtml.isEmpty());
}

void EntryTextTest::testOutlookTeamsText()
{
    const QString description = QStringLiteral(
        "________________________________________________________________________________\n"
        "Microsoft Teams meeting\nJoin on your computer, mobile app or room device\n"
        "Click here to join the meeting<https://teams.microsoft.com/l/meetup-join/19%3ameeting_B%40thread.v2/0?context=%7b%7d>\n"
        "Meeting ID: 123 456 789\nPasscode: abc123\n\n\n\n"
        "________________________________________________________________________________");
    const auto incidence = eventFrom(QString());
    incidence->setDescription(description, false);
    const auto text = EntryText::fromIncidence(incidence);
    QCOMPARE(text.joinService, QStringLiteral("Microsoft Teams"));
    QCOMPARE(text.joinUrl, QStringLiteral("https://teams.microsoft.com/l/meetup-join/19%3ameeting_B%40thread.v2/0?context=%7b%7d"));
    QVERIFY2(!text.descriptionHtml.contains(QLatin1String("____")), qPrintable(text.descriptionHtml));
    QVERIFY2(!text.descriptionHtml.contains(QLatin1String("&lt;")), qPrintable(text.descriptionHtml));
    QVERIFY2(!text.descriptionHtml.contains(QLatin1String("&gt;")), qPrintable(text.descriptionHtml));
    QVERIFY2(text.descriptionHtml.startsWith(QLatin1String("Microsoft Teams meeting<br>")), qPrintable(text.descriptionHtml));
    QVERIFY2(text.descriptionHtml.contains(QLatin1String("<br><a href=\"https://teams.microsoft.com/l/meetup-join/19%3ameeting_B%40thread.v2/0?context=%7b%7d\">Click here to join the meeting</a><br>")),
             qPrintable(text.descriptionHtml));
    QVERIFY2(!text.descriptionHtml.contains(QLatin1String("<br><br><br>")), qPrintable(text.descriptionHtml));
}

void EntryTextTest::testHtmlDescription()
{
    const QString html = QStringLiteral(
        "<html><head><style>p{color:red}</style></head><body><b>Agenda</b><br><ul><li>Budget</li><li>Hiring &amp; plans</li></ul>"
        "<p>Notes: <a href=\"https://www.google.com/url?q=https://example.org/notes&amp;sa=D\">shared notes</a> and https://example.org/raw</p>"
        "<img src=\"https://tracker.example/pixel.png\"><script>alert(1)</script><a href=\"javascript:alert(2)\">bad</a></body></html>");
    const auto incidence = eventFrom(QString());
    incidence->setDescription(html, true);
    const auto text = EntryText::fromIncidence(incidence);
    const QString &out = text.descriptionHtml;
    QVERIFY2(out.startsWith(QStringLiteral("<b>Agenda</b><br>• Budget<br>• Hiring &amp; plans<br>Notes: ")), qPrintable(out));
    QVERIFY2(out.contains(QLatin1String("<a href=\"https://example.org/notes\">shared notes</a>")), qPrintable(out));
    QVERIFY2(out.contains(QLatin1String("<a href=\"https://example.org/raw\">example.org/raw</a>")), qPrintable(out));
    QVERIFY2(!out.contains(QLatin1String("img")) && !out.contains(QLatin1String("tracker")), qPrintable(out));
    QVERIFY2(!out.contains(QLatin1String("alert")) && !out.contains(QLatin1String("color")), qPrintable(out));
    QVERIFY2(!out.contains(QLatin1String("javascript")), qPrintable(out));
    QVERIFY2(out.contains(QLatin1String("bad")), qPrintable(out));

    // Edited as plain text.
    const QString &edit = text.descriptionEdit;
    QVERIFY2(!edit.contains(QLatin1Char('<')), qPrintable(edit));
    QVERIFY2(edit.startsWith(QLatin1String("Agenda\n")), qPrintable(edit));
    QVERIFY2(edit.contains(QStringLiteral("• Hiring & plans")), qPrintable(edit));

    // HTML that the calendar did not mark as such.
    incidence->setDescription(QStringLiteral("Line one<br>Line <b>two</b>"), false);
    QCOMPARE(EntryText::fromIncidence(incidence).descriptionHtml, QStringLiteral("Line one<br>Line <b>two</b>"));
}

void EntryTextTest::testDescriptionOnlyJoinLink()
{
    const auto incidence = eventFrom(QStringLiteral("DESCRIPTION:https://us05web.zoom.us/j/111222333?pwd=abc\r\n"));
    const auto text = EntryText::fromIncidence(incidence);
    QCOMPARE(text.joinService, QStringLiteral("Zoom"));
    QVERIFY(text.descriptionIsJoinLink);
    QVERIFY(!text.descriptionHtml.isEmpty());
}

void EntryTextTest::testLinkLabels_data()
{
    QTest::addColumn<QString>("url");
    QTest::addColumn<QString>("label");
    QTest::newRow("host and path") << QStringLiteral("https://www.example.org/docs/page") << QStringLiteral("example.org/docs/page");
    QTest::newRow("decoded path") << QStringLiteral("https://example.org/%D0%BA%D0%BD%D0%B8%D0%B3%D0%B0") << QStringLiteral("example.org/книга");
    QTest::newRow("query only when no path") << QStringLiteral("https://example.org/?q=%D0%B0%D0%B1%D0%B2") << QStringLiteral("example.org?q=абв");
    QTest::newRow("long, middle left out") << QStringLiteral("https://example.org/a-very-long-path/with/many/parts/that/goes/on/and/on/end")
                                           << QStringLiteral("example.org/a-very-long-path/wi…es/on/and/on/end");
    QTest::newRow("google redirect") << QStringLiteral("https://www.google.com/url?q=https://example.org/x&sa=D") << QStringLiteral("example.org/x");
}

void EntryTextTest::testLinkLabels()
{
    QFETCH(QString, url);
    QFETCH(QString, label);
    QCOMPARE(DescriptionText::linkLabel(url), label);
}

void EntryTextTest::testPlainLinks_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("html");
    QTest::newRow("sentence end") << QStringLiteral("See https://example.org/a.") << QStringLiteral("See <a href=\"https://example.org/a\">example.org/a</a>.");
    QTest::newRow("in brackets") << QStringLiteral("(https://example.org/a)") << QStringLiteral("(<a href=\"https://example.org/a\">example.org/a</a>)");
    QTest::newRow("own brackets") << QStringLiteral("https://en.wikipedia.org/wiki/Foo_(bar)")
                                  << QStringLiteral("<a href=\"https://en.wikipedia.org/wiki/Foo_(bar)\">en.wikipedia.org/wiki/Foo_(bar)</a>");
    QTest::newRow("www") << QStringLiteral("www.example.org") << QStringLiteral("<a href=\"https://www.example.org\">example.org</a>");
    QTest::newRow("escaped text") << QStringLiteral("a < b & c\nnext") << QStringLiteral("a &lt; b &amp; c<br>next");
    QTest::newRow("outlook labels") << QStringLiteral("Download Teams<https://example.org/download> | Join on the web<https://example.org/web>")
                                    << QStringLiteral("<a href=\"https://example.org/download\">Download Teams</a> | <a href=\"https://example.org/web\">Join on the web</a>");
    QTest::newRow("bare angle link") << QStringLiteral("Notes: <https://example.org/n>")
                                     << QStringLiteral("Notes: <a href=\"https://example.org/n\">example.org/n</a>");
    QTest::newRow("e-mail") << QStringLiteral("Write to sales@example.com.") << QStringLiteral("Write to <a href=\"mailto:sales@example.com\">sales@example.com</a>.");
    QTest::newRow("ampersand in link") << QStringLiteral("https://example.org/?a=1&b=2")
                                       << QStringLiteral("<a href=\"https://example.org/?a=1&amp;b=2\">example.org?a=1&amp;b=2</a>");
}

void EntryTextTest::testPlainLinks()
{
    QFETCH(QString, text);
    QFETCH(QString, html);
    QCOMPARE(DescriptionText::plainToHtml(text), html);
}

void EntryTextTest::testTitleLinkUrlAndAttachments()
{
    const auto incidence = eventFrom(
        QStringLiteral("URL:https://example.org/event\r\n"
                       "ATTACH;FMTTYPE=application/pdf;X-LABEL=Agenda.pdf:https://files.example.org/agenda.pdf\r\n"
                       "ATTACH:https://docs.example.org/document/d/1abc/edit\r\n"));
    incidence->setSummary(QStringLiteral("Read https://pub.dev/packages/http"));
    const auto text = EntryText::fromIncidence(incidence);
    QCOMPARE(text.titleHtml, QStringLiteral("Read <a href=\"https://pub.dev/packages/http\">pub.dev/packages/http</a>"));
    QCOMPARE(text.linkHtml, QStringLiteral("<a href=\"https://example.org/event\">example.org/event</a>"));
    QCOMPARE(text.attachments.size(), 2);
    QCOMPARE(text.attachments.at(0).toMap().value(QStringLiteral("label")).toString(), QStringLiteral("Agenda.pdf"));
    QCOMPARE(text.attachments.at(1).toMap().value(QStringLiteral("label")).toString(), QStringLiteral("docs.example.org/document/d/1abc/edit"));

    incidence->setSummary(QStringLiteral("No link here"));
    QVERIFY(EntryText::fromIncidence(incidence).titleHtml.isEmpty());
}

#include "moc_entrytexttest.cpp"
