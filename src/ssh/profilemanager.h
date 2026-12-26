// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "config/profilestore.h"
#include "domain/connectionstate.h"
#include "domain/profile.h"
#include "ssh/connectioncontroller.h"
#include "ssh/scheduler.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>

namespace kstm {

class ProfileManager : public QObject
{
    Q_OBJECT
  public:
    using ProcessFactory = ConnectionController::ProcessFactory;

    ProfileManager(ProfileStore store, ProcessFactory factory, Scheduler* scheduler,
                   QString askpassPath = QString(), QObject* parent = nullptr);
    ~ProfileManager() override;

    bool load(QString* error = nullptr);
    const QList<Profile>& profiles() const
    {
        return m_profiles;
    }
    const Profile* profile(const QString& id) const;
    int indexOf(const QString& id) const;

    bool addProfile(const Profile& profile, QString* error = nullptr);
    bool updateProfile(const Profile& profile, QString* error = nullptr);
    bool removeProfile(const QString& id, QString* error = nullptr);
    bool importProfiles(const QList<Profile>& profiles, QString* error = nullptr);

    bool connectProfile(const QString& id, QString* error = nullptr);
    void disconnectProfile(const QString& id);
    void connectAutoProfiles();
    void shutdown();

    ConnectionState state(const QString& id) const;
    QStringList log(const QString& id) const;
    SshCommand commandFor(const QString& id) const;
    QString askpassPath() const
    {
        return m_askpassPath;
    }

  Q_SIGNALS:
    void profilesChanged();
    void stateChanged(const QString& id, kstm::ConnectionState state);
    void logReceived(const QString& id, const QString& text);
    void failure(const QString& id, const QString& message);

  private:
    ConnectionController* controller(const QString& id) const;
    ConnectionController* ensureController(const QString& id);
    void clearControllers();
    static QString uniqueName(const QString& requested, QSet<QString>& usedNames);

    ProfileStore m_store;
    ProcessFactory m_factory;
    Scheduler* m_scheduler;
    QString m_askpassPath;
    QList<Profile> m_profiles;
    QHash<QString, ConnectionController*> m_controllers;
};

} // namespace kstm
