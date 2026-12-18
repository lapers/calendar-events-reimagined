/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>

class ExceptionTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void testExceptionReplacesOccurrence();
    void testAllDayExceptionReplacesOccurrence();
    void testCancelledStatusHidesOccurrenceAndSeries();
    void testCancelledDetection_data();
    void testCancelledDetection();
};
