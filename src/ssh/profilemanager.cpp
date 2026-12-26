// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ssh/profilemanager.h"

#include "domain/validation.h"
#include "ssh/commandbuilder.h"

#include <QSet>
#include <QUuid>

namespace kstm {

namespace {

QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString validationMessage(const ValidationResult& result)
{
    return result.errors.join(QLatin1Char('\n'));
}

} // namespace

ProfileManager::ProfileManager(ProfileStore store, ProcessFactory factory, Scheduler* scheduler,
                               QString askpassPath, QObject* parent)
    : QObject(parent), m_store(std::move(store)), m_factory(std::move(factory)),
      m_scheduler(scheduler), m_askpassPath(std::move(askpassPath))
{
}

ProfileManager::~ProfileManager()
{
    shutdown();
}

bool ProfileManager::load(QString* error)
{
    const LoadResult result = m_store.load();
    if (!result.isOk()) {
        if (error) {
            *error = result.error;
        }
        return false;
    }
    clearControllers();
    m_profiles = result.profiles;
    Q_EMIT profilesChanged();
    return true;
}

const Profile* ProfileManager::profile(const QString& id) const
{
    const int index = indexOf(id);
    if (index < 0) {
        return nullptr;
    }
    return &m_profiles.at(index);
}

int ProfileManager::indexOf(const QString& id) const
{
    for (int i = 0; i < m_profiles.size(); ++i) {
        if (m_profiles.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

bool ProfileManager::addProfile(const Profile& profile, QString* error)
{
    const ValidationResult validation = validateProfile(profile);
    if (!validation.isValid()) {
        if (error) {
            *error = validationMessage(validation);
        }
        return false;
    }
    Profile candidate = profile;
    if (candidate.id.isEmpty()) {
        candidate.id = newId();
    }
    for (const Profile& existing : m_profiles) {
        if (existing.id == candidate.id) {
            if (error) {
                *error = QStringLiteral("A profile with this id already exists.");
            }
            return false;
        }
        if (existing.name.trimmed().compare(candidate.name.trimmed(), Qt::CaseInsensitive) == 0) {
            if (error) {
                *error =
                    QStringLiteral("A profile named \"%1\" already exists.").arg(candidate.name);
            }
            return false;
        }
    }

    QList<Profile> updated = m_profiles;
    updated.append(candidate);
    if (!m_store.save(updated, error)) {
        return false;
    }
    m_profiles = updated;
    Q_EMIT profilesChanged();
    return true;
}

bool ProfileManager::updateProfile(const Profile& profile, QString* error)
{
    const int index = indexOf(profile.id);
    if (index < 0) {
        if (error) {
            *error = QStringLiteral("Profile not found.");
        }
        return false;
    }
    if (const ConnectionController* c = controller(profile.id); c && c->isActive()) {
        if (error) {
            *error = QStringLiteral("Disconnect the profile before editing it.");
        }
        return false;
    }
    const ValidationResult validation = validateProfile(profile);
    if (!validation.isValid()) {
        if (error) {
            *error = validationMessage(validation);
        }
        return false;
    }
    for (int i = 0; i < m_profiles.size(); ++i) {
        if (i != index && m_profiles.at(i).name.trimmed().compare(profile.name.trimmed(),
                                                                  Qt::CaseInsensitive) == 0) {
            if (error) {
                *error = QStringLiteral("A profile named \"%1\" already exists.").arg(profile.name);
            }
            return false;
        }
    }

    QList<Profile> updated = m_profiles;
    updated[index] = profile;
    if (!m_store.save(updated, error)) {
        return false;
    }
    m_profiles = updated;
    Q_EMIT profilesChanged();
    return true;
}

bool ProfileManager::removeProfile(const QString& id, QString* error)
{
    const int index = indexOf(id);
    if (index < 0) {
        if (error) {
            *error = QStringLiteral("Profile not found.");
        }
        return false;
    }
    if (const ConnectionController* c = controller(id); c && c->isActive()) {
        if (error) {
            *error = QStringLiteral("Disconnect the profile before removing it.");
        }
        return false;
    }

    QList<Profile> updated = m_profiles;
    updated.removeAt(index);
    if (!m_store.save(updated, error)) {
        return false;
    }
    if (ConnectionController* c = m_controllers.take(id)) {
        delete c;
    }
    m_profiles = updated;
    Q_EMIT profilesChanged();
    return true;
}

bool ProfileManager::importProfiles(const QList<Profile>& profiles, QString* error)
{
    if (profiles.isEmpty()) {
        return true;
    }

    QSet<QString> usedNames;
    for (const Profile& existing : m_profiles) {
        usedNames.insert(existing.name.trimmed().toLower());
    }

    QList<Profile> updated = m_profiles;
    for (const Profile& imported : profiles) {
        Profile candidate = imported;
        candidate.id = newId();
        candidate.name = uniqueName(candidate.name, usedNames);
        const ValidationResult validation = validateProfile(candidate);
        if (!validation.isValid()) {
            if (error) {
                *error =
                    QStringLiteral("%1: %2").arg(candidate.name, validationMessage(validation));
            }
            return false;
        }
        for (Tunnel& tunnel : candidate.tunnels) {
            if (tunnel.id.isEmpty()) {
                tunnel.id = newId();
            }
        }
        updated.append(candidate);
    }

    if (!m_store.save(updated, error)) {
        return false;
    }
    m_profiles = updated;
    Q_EMIT profilesChanged();
    return true;
}

bool ProfileManager::connectProfile(const QString& id, QString* error)
{
    const Profile* stored = profile(id);
    if (!stored) {
        if (error) {
            *error = QStringLiteral("Profile not found.");
        }
        return false;
    }
    if (ConnectionController* existing = controller(id); existing && existing->isActive()) {
        if (error) {
            *error = QStringLiteral("Profile is already active.");
        }
        return false;
    }
    const ValidationResult validation = validateProfile(*stored);
    if (!validation.isValid()) {
        if (error) {
            *error = validationMessage(validation);
        }
        return false;
    }

    ConnectionOptions options;
    options.autoRestart = stored->autoRestart;
    options.maxRestarts = stored->maxRestarts;

    ConnectionController* c = ensureController(id);
    const bool started = c->start(buildSshCommand(*stored, m_askpassPath), options);
    if (!started && error) {
        *error = QStringLiteral("Profile is already active.");
    }
    return started;
}

void ProfileManager::disconnectProfile(const QString& id)
{
    if (ConnectionController* c = controller(id)) {
        c->disconnect();
    }
}

void ProfileManager::connectAutoProfiles()
{
    const QList<Profile> profiles = m_profiles;
    for (const Profile& p : profiles) {
        if (p.autoConnect) {
            QString ignored;
            connectProfile(p.id, &ignored);
        }
    }
}

void ProfileManager::shutdown()
{
    const auto controllers = m_controllers;
    for (ConnectionController* c : controllers) {
        c->disconnect();
    }
    clearControllers();
}

ConnectionState ProfileManager::state(const QString& id) const
{
    if (const ConnectionController* c = controller(id)) {
        return c->state();
    }
    return ConnectionState::Disconnected;
}

QStringList ProfileManager::log(const QString& id) const
{
    if (const ConnectionController* c = controller(id)) {
        return c->log();
    }
    return {};
}

SshCommand ProfileManager::commandFor(const QString& id) const
{
    if (const Profile* p = profile(id)) {
        return buildSshCommand(*p, m_askpassPath);
    }
    return {};
}

ConnectionController* ProfileManager::controller(const QString& id) const
{
    return m_controllers.value(id, nullptr);
}

ConnectionController* ProfileManager::ensureController(const QString& id)
{
    if (ConnectionController* existing = controller(id)) {
        return existing;
    }
    auto* c = new ConnectionController(m_factory, m_scheduler, this);
    connect(c, &ConnectionController::stateChanged, this,
            [this, id](ConnectionState state) { Q_EMIT stateChanged(id, state); });
    connect(c, &ConnectionController::logReceived, this,
            [this, id](const QString& text) { Q_EMIT logReceived(id, text); });
    connect(c, &ConnectionController::failure, this,
            [this, id](const QString& message) { Q_EMIT failure(id, message); });
    m_controllers.insert(id, c);
    return c;
}

void ProfileManager::clearControllers()
{
    const auto controllers = m_controllers;
    m_controllers.clear();
    for (ConnectionController* c : controllers) {
        delete c;
    }
}

QString ProfileManager::uniqueName(const QString& requested, QSet<QString>& usedNames)
{
    QString base = requested.trimmed();
    if (base.isEmpty()) {
        base = QStringLiteral("Imported profile");
    }
    QString candidate = base;
    int suffix = 2;
    while (usedNames.contains(candidate.toLower())) {
        candidate = QStringLiteral("%1 (%2)").arg(base).arg(suffix++);
    }
    usedNames.insert(candidate.toLower());
    return candidate;
}

} // namespace kstm
