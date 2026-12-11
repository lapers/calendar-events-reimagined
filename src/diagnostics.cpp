/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "diagnostics.h"
#include "pimeventsplugin_debug.h"

#include <QDateTime>
#include <QMutex>
#include <QSet>
#include <QStringList>

namespace
{
constexpr int MaxBreadcrumbs = 40;

QMutex &mutex()
{
    static QMutex m;
    return m;
}

QStringList &crumbs()
{
    static QStringList list;
    return list;
}

QSet<QString> &warnedKeys()
{
    static QSet<QString> keys;
    return keys;
}
}

void Diagnostics::breadcrumb(const QString &event)
{
    QMutexLocker lock(&mutex());
    auto &list = crumbs();
    list.append(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz ")) + event);
    while (list.size() > MaxBreadcrumbs) {
        list.removeFirst();
    }
}

QString Diagnostics::recentHistory()
{
    QMutexLocker lock(&mutex());
    return crumbs().join(QLatin1String("\n    "));
}

void Diagnostics::error(const QString &what)
{
    const QString history = recentHistory();
    qCWarning(PIMEVENTSPLUGIN_LOG).noquote() << what << "\n  recent plugin events (oldest first):\n    " << (history.isEmpty() ? QStringLiteral("(none)") : history);
    breadcrumb(QStringLiteral("ERROR ") + what);
}

void Diagnostics::warningOnce(const QString &key, const QString &what)
{
    {
        QMutexLocker lock(&mutex());
        if (warnedKeys().contains(key)) {
            return;
        }
        warnedKeys().insert(key);
    }
    qCWarning(PIMEVENTSPLUGIN_LOG).noquote() << what;
    breadcrumb(QStringLiteral("WARN ") + what);
}
