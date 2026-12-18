/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>

class EntryTextTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void testJoinSources_data();
    void testJoinSources();
    void testGoogleInviteBlock();
    void testOutlookTeamsText();
    void testHtmlDescription();
    void testDescriptionOnlyJoinLink();
    void testLinkLabels_data();
    void testLinkLabels();
    void testPlainLinks_data();
    void testPlainLinks();
    void testTitleLinkUrlAndAttachments();
};
