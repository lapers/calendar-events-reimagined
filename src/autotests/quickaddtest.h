/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>

class QuickAddTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void testParse_data();
    void testParse();
};
