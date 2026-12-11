/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QString>

/**
 * Diagnostics for the plugin, which runs inside plasmashell and so has no
 * window of its own: everything goes to the journal through the
 * org.kde.pim.pimeventsreimagined logging category.
 *
 * breadcrumb() records a short line in an in-memory ring buffer (no log
 * output); error() logs a warning with its context and appends the recent
 * breadcrumbs, so a failure in the journal shows what led up to it.
 */
namespace Diagnostics
{
void breadcrumb(const QString &event);
void error(const QString &what);
void warningOnce(const QString &key, const QString &what);
QString recentHistory();
}
