/*
 * SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "accountwatch.h"
#include "accountproblems.h"
#include "diagnostics.h"
#include "pimeventsplugin_debug.h"
#include "taskregistry.h"

#include <Akonadi/AgentInstance>
#include <Akonadi/AgentManager>
#include <Akonadi/AgentType>
#include <Akonadi/Collection>
#include <Akonadi/ServerManager>

#include <KConfigGroup>
#include <KLocalizedString>
#include <KNotification>
#include <KSharedConfig>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QHash>
#include <QPointer>
#include <QSet>
#include <QTimer>

namespace AccountWatchDetail
{
const QString demoAccount = QStringLiteral("demo_google_resource");

bool isCalendarResource(const Akonadi::AgentInstance &instance)
{
    if (!instance.isValid() || !instance.type().capabilities().contains(QLatin1String("Resource"))) {
        return false;
    }
    const QStringList types = instance.type().mimeTypes();
    for (const QString &type : types) {
        if (type == QLatin1String("text/calendar") || type.startsWith(QLatin1String("application/x-vnd.akonadi.calendar"))) {
            return true;
        }
    }
    return false;
}

QString demoState()
{
    return qEnvironmentVariable("PIMEVENTS_REIMAGINED_DEMO_STATE");
}

/// One per process: watches Akonadi for every AccountWatch in QML.
class AccountMonitor : public QObject
{
    Q_OBJECT
public:
    static AccountMonitor *self()
    {
        static QPointer<AccountMonitor> monitor;
        if (!monitor) {
            monitor = new AccountMonitor(QCoreApplication::instance());
        }
        return monitor;
    }

    QHash<QString, AccountProblems::State> states;
    QHash<QString, QString> names;

    void hide(const QString &id)
    {
        auto it = states.find(id);
        if (it == states.end()) {
            return;
        }
        it->hidden = true;
        qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << "Account warning hidden by the person:" << names.value(id, id);
        save(id);
        Q_EMIT changed();
    }

    void fix(const QString &id)
    {
        Diagnostics::breadcrumb(QStringLiteral("account %1: settings opened").arg(id));
        qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << "Opening the settings of" << names.value(id, id) << "(" << id << ") to sign in again";
        const QString service = Akonadi::ServerManager::agentServiceName(Akonadi::ServerManager::Resource, id);
        if (!mWaitingForDialog.contains(id)) {
            mWaitingForDialog.insert(id);
            QDBusConnection::sessionBus().connect(service,
                                                  QStringLiteral("/"),
                                                  QStringLiteral("org.freedesktop.Akonadi.Agent.Control"),
                                                  QStringLiteral("configurationDialogAccepted"),
                                                  this,
                                                  SLOT(dialogAccepted()));
        }
        mLastFixed = id;
        auto call = QDBusMessage::createMethodCall(service, QStringLiteral("/"), QStringLiteral("org.freedesktop.Akonadi.Agent.Control"), QStringLiteral("configure"));
        call << qlonglong(0);
        if (!QDBusConnection::sessionBus().send(call)) {
            Diagnostics::error(QStringLiteral("Opening the settings of %1 failed: %2").arg(id, QDBusConnection::sessionBus().lastError().message()));
        }
    }

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void dialogAccepted()
    {
        // The resource does not say which one: sync the one opened last.
        const QString id = mLastFixed;
        qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << "Settings of" << names.value(id, id) << "accepted; syncing it now";
        Akonadi::AgentManager::self()->instance(id).synchronize();
    }

private:
    explicit AccountMonitor(QObject *parent)
        : QObject(parent)
    {
        if (demoState().startsWith(QLatin1String("account"))) {
            AccountProblems::State s;
            s.failedRuns = 3;
            s.message = QStringLiteral("Failed to refresh tokens");
            s.since = QDateTime(QDate(2026, 12, 12), QTime(2, 44));
            states.insert(demoAccount, s);
            names.insert(demoAccount, QStringLiteral("Google Groupware (alex@example.com)"));
            return;
        }
        load();
        auto manager = Akonadi::AgentManager::self();
        connect(manager, &Akonadi::AgentManager::instanceStatusChanged, this, [this](const Akonadi::AgentInstance &instance) {
            if (!isCalendarResource(instance) || !Akonadi::ServerManager::isRunning()) {
                // While Akonadi (re)starts, every resource is briefly "Unable to start".
                return;
            }
            names.insert(instance.identifier(), instance.name());
            if (instance.status() == Akonadi::AgentInstance::Broken && !mConfirmingBroken.contains(instance.identifier())) {
                confirmBroken(instance.identifier());
                return;
            }
            statusChanged(instance, false);
        });

        connect(manager, &Akonadi::AgentManager::instanceError, this, [this](const Akonadi::AgentInstance &instance, const QString &message) {
            if (!isCalendarResource(instance) || !Akonadi::ServerManager::isRunning()) {
                return;
            }
            names.insert(instance.identifier(), instance.name());
            Diagnostics::breadcrumb(QStringLiteral("account %1 error: %2").arg(instance.identifier(), message));
            qCWarning(PIMEVENTSPLUGIN_LOG).noquote() << "Calendar account" << instance.name() << "(" << instance.identifier() << ") reported an error:" << message;
            auto &s = states[instance.identifier()];
            update(instance.identifier(), AccountProblems::error(s, message, QDateTime::currentDateTime()));
        });
        connect(manager, &Akonadi::AgentManager::instanceRemoved, this, [this](const Akonadi::AgentInstance &instance) {
            if (states.remove(instance.identifier())) {
                save(instance.identifier());
                Q_EMIT changed();
            }
        });
        // A resource that is already broken when the clock starts.
        const auto instances = manager->instances();
        QStringList watched;
        for (const auto &instance : instances) {
            if (!isCalendarResource(instance)) {
                continue;
            }
            names.insert(instance.identifier(), instance.name());
            watched << QStringLiteral("%1 (%2)").arg(instance.name(), instance.identifier());
            if (instance.status() == Akonadi::AgentInstance::Broken) {
                confirmBroken(instance.identifier());
            }
        }
        qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << "Watching calendar accounts for failed syncs:" << watched.join(QStringLiteral(", "));
        for (auto it = states.cbegin(); it != states.cend(); ++it) {
            if (it->isProblem()) {
                qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << "Calendar account" << names.value(it.key(), it.key()) << "has not synced since"
                                                      << it->since.toString(Qt::ISODate) << ":" << it->message << (it->hidden ? "(warning hidden)" : "");
            }
        }
    }

    /// A Broken status counts only if it lasts: Akonadi restarts and agent
    /// restarts pass through "Unable to start" for a moment.
    void confirmBroken(const QString &id)
    {
        mConfirmingBroken.insert(id);
        QTimer::singleShot(std::chrono::minutes(2), this, [this, id]() {
            mConfirmingBroken.remove(id);
            const auto instance = Akonadi::AgentManager::self()->instance(id);
            if (Akonadi::ServerManager::isRunning() && instance.isValid() && instance.status() == Akonadi::AgentInstance::Broken) {
                statusChanged(instance, true);
            }
        });
    }

    void statusChanged(const Akonadi::AgentInstance &instance, bool confirmedBroken)
    {
        auto &s = states[instance.identifier()];
        const bool running = instance.status() == Akonadi::AgentInstance::Running;
        const bool broken = confirmedBroken && instance.status() == Akonadi::AgentInstance::Broken;
        const int failedBefore = s.failedRuns;
        const bool shownChanged = AccountProblems::statusChanged(s, running, broken, instance.statusMessage(), QDateTime::currentDateTime());
        if (s.failedRuns != failedBefore && s.failedRuns > 0) {
            Diagnostics::error(QStringLiteral("Sync of %1 (%2) failed %3 time(s) in a row since %4: %5")
                                   .arg(instance.name(), instance.identifier())
                                   .arg(s.failedRuns)
                                   .arg(s.since.toString(Qt::ISODate), s.message));
        }
        if (broken) {
            Diagnostics::warningOnce(QStringLiteral("broken ") + instance.identifier(),
                                     QStringLiteral("%1 (%2) reports itself broken: %3").arg(instance.name(), instance.identifier(), instance.statusMessage()));
        }
        update(instance.identifier(), shownChanged);
    }

    void update(const QString &id, bool shownChanged)
    {
        auto &s = states[id];
        if (s.isProblem() && !s.notified) {
            s.notified = true;
            notify(id, s);
        }
        save(id);
        if (!s.isProblem() && s.failedRuns == 0 && !s.broken) {
            if (shownChanged) {
                qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << "Calendar account" << names.value(id, id) << "syncs again";
            }
        }
        if (shownChanged) {
            Q_EMIT changed();
        }
    }

    void notify(const QString &id, const AccountProblems::State &s)
    {
        const QString name = names.value(id, id);
        const bool signIn = AccountProblems::looksLikeSignIn(s);
        qCWarning(PIMEVENTSPLUGIN_LOG).noquote() << "Telling the person once:" << name << "does not sync:" << s.message;
        auto n = new KNotification(QStringLiteral("notification"), KNotification::CloseOnTimeout);
        n->setComponentName(QStringLiteral("plasma_workspace"));
        n->setIconName(QStringLiteral("view-calendar"));
        n->setTitle(i18nc("@title %1 is the account, e.g. Google Groupware (me@example.com)", "%1 is not updating", name));
        n->setText(signIn ? i18nc("@info %1 is the reason from the account", "The calendar shows what it had before: %1. Sign in again to see new changes.", s.message)
                          : i18nc("@info %1 is the reason from the account", "The calendar shows what it had before: %1.", s.message));
        auto action = n->addAction(signIn ? i18nc("@action", "Sign in again…") : i18nc("@action", "Open account settings…"));
        connect(action, &KNotificationAction::activated, this, [this, id]() {
            fix(id);
        });
        n->sendEvent();
    }

    static KConfigGroup group()
    {
        return KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("PIMEventsPlugin")).group(QStringLiteral("Accounts"));
    }

    void load()
    {
        const KConfigGroup accounts = group();
        const QStringList ids = accounts.groupList();
        for (const QString &id : ids) {
            const KConfigGroup g = accounts.group(id);
            AccountProblems::State s;
            s.failedRuns = g.readEntry("failedRuns", 0);
            s.broken = g.readEntry("broken", false);
            s.message = g.readEntry("message", QString());
            s.since = g.readEntry("since", QDateTime());
            s.notified = g.readEntry("notified", false);
            s.hidden = g.readEntry("hidden", false);
            names.insert(id, g.readEntry("name", id));
            states.insert(id, s);
        }
    }

    void save(const QString &id)
    {
        KConfigGroup accounts = group();
        const auto it = states.constFind(id);
        if (it == states.cend() || (it->failedRuns == 0 && !it->broken)) {
            if (accounts.hasGroup(id)) {
                accounts.deleteGroup(id);
                accounts.sync();
            }
            return;
        }
        KConfigGroup g = accounts.group(id);
        g.writeEntry("name", names.value(id, id));
        g.writeEntry("failedRuns", it->failedRuns);
        g.writeEntry("broken", it->broken);
        g.writeEntry("message", it->message);
        g.writeEntry("since", it->since);
        g.writeEntry("notified", it->notified);
        g.writeEntry("hidden", it->hidden);
        g.sync();
    }

    QSet<QString> mWaitingForDialog;
    QSet<QString> mConfirmingBroken;
    QString mLastFixed;
};
}

using namespace AccountWatchDetail;

AccountWatch::AccountWatch(QObject *parent)
    : QObject(parent)
{
    connect(AccountMonitor::self(), &AccountMonitor::changed, this, &AccountWatch::problemsChanged);
}

QVariantList AccountWatch::problems() const
{
    QVariantList out;
    const auto monitor = AccountMonitor::self();
    for (auto it = monitor->states.cbegin(); it != monitor->states.cend(); ++it) {
        if (!it->isProblem() || it->hidden) {
            continue;
        }
        out << QVariantMap{
            {QStringLiteral("id"), it.key()},
            {QStringLiteral("name"), monitor->names.value(it.key(), it.key())},
            {QStringLiteral("message"), it->message},
            {QStringLiteral("since"), it->since},
            {QStringLiteral("signIn"), AccountProblems::looksLikeSignIn(*it)},
        };
    }
    return out;
}

void AccountWatch::fix(const QString &id)
{
    if (id == demoAccount) {
        return;
    }
    AccountMonitor::self()->fix(id);
}

void AccountWatch::refreshCalendars()
{
    static QDateTime last;
    const QDateTime now = QDateTime::currentDateTime();
    if (last.isValid() && last.secsTo(now) < 5 * 60) {
        return;
    }
    const QVariantList shown = qApp ? qApp->property(TaskRegistry::shownCollectionsPropertyName()).toList() : QVariantList();
    if (shown.isEmpty()) {
        return;
    }
    QStringList what;
    for (const QVariant &v : shown) {
        const QVariantMap entry = v.toMap();
        Akonadi::Collection collection(entry.value(QStringLiteral("id")).toLongLong());
        collection.setResource(entry.value(QStringLiteral("resource")).toString());
        if (!collection.isValid() || collection.resource().isEmpty()) {
            continue;
        }
        Akonadi::AgentManager::self()->synchronizeCollection(collection, false);
        what << QString::number(collection.id());
    }
    qCInfo(PIMEVENTSPLUGIN_LOG).noquote() << "Popup opened: asked Akonadi to sync" << what.size() << "calendars (" << what.join(QStringLiteral(", ")) << ")"
                                          << (last.isValid() ? QStringLiteral("; last time %1 min ago").arg(last.secsTo(now) / 60) : QString());
    Diagnostics::breadcrumb(QStringLiteral("refresh on open: %1 calendars").arg(what.size()));
    last = now;
}

void AccountWatch::hide(const QString &id)
{
    AccountMonitor::self()->hide(id);
}

#include "accountwatch.moc"
