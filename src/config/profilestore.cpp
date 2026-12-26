// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "config/profilestore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

namespace kstm {

namespace {

constexpr int kSchemaVersion = 1;

QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QJsonObject tunnelToJson(const Tunnel &tunnel)
{
    return QJsonObject{
        {QStringLiteral("id"), tunnel.id},
        {QStringLiteral("name"), tunnel.name},
        {QStringLiteral("type"), tunnelTypeToString(tunnel.type)},
        {QStringLiteral("bindAddress"), tunnel.bindAddress},
        {QStringLiteral("listenPort"), tunnel.listenPort},
        {QStringLiteral("remoteHost"), tunnel.remoteHost},
        {QStringLiteral("remotePort"), tunnel.remotePort},
        {QStringLiteral("enabled"), tunnel.enabled},
    };
}

QJsonObject profileToJson(const Profile &profile)
{
    QJsonArray tunnels;
    for (const Tunnel &tunnel : profile.tunnels) {
        tunnels.append(tunnelToJson(tunnel));
    }
    return QJsonObject{
        {QStringLiteral("id"), profile.id},
        {QStringLiteral("name"), profile.name},
        {QStringLiteral("host"), profile.host},
        {QStringLiteral("port"), profile.port},
        {QStringLiteral("user"), profile.user},
        {QStringLiteral("identityFile"), profile.identityFile},
        {QStringLiteral("askpass"), profile.askpass},
        {QStringLiteral("acceptNewHostKeys"), profile.acceptNewHostKeys},
        {QStringLiteral("autoConnect"), profile.autoConnect},
        {QStringLiteral("autoRestart"), profile.autoRestart},
        {QStringLiteral("maxRestarts"), profile.maxRestarts},
        {QStringLiteral("tunnels"), tunnels},
    };
}

QByteArray serializeProfiles(const QList<Profile> &profiles)
{
    QJsonArray array;
    for (const Profile &profile : profiles) {
        array.append(profileToJson(profile));
    }
    const QJsonObject root{
        {QStringLiteral("version"), kSchemaVersion},
        {QStringLiteral("profiles"), array},
    };
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

bool parseTunnel(const QJsonValue &value, Tunnel *tunnel, int index, QString *error)
{
    if (!value.isObject()) {
        return fail(error, QStringLiteral("Tunnel #%1 must be an object.").arg(index + 1));
    }
    const QJsonObject object = value.toObject();
    tunnel->id = object.value(QStringLiteral("id")).toString();
    if (tunnel->id.isEmpty()) {
        tunnel->id = newId();
    }
    tunnel->name = object.value(QStringLiteral("name")).toString();

    const QString typeText = object.value(QStringLiteral("type")).toString(QStringLiteral("local"));
    const auto type = tunnelTypeFromString(typeText);
    if (!type) {
        return fail(error,
                    QStringLiteral("Tunnel #%1 has an invalid type \"%2\".").arg(index + 1).arg(typeText));
    }
    tunnel->type = *type;
    tunnel->bindAddress =
        object.value(QStringLiteral("bindAddress")).toString(QStringLiteral("127.0.0.1"));
    tunnel->listenPort = object.value(QStringLiteral("listenPort")).toInt(8080);
    tunnel->remoteHost =
        object.value(QStringLiteral("remoteHost")).toString(QStringLiteral("localhost"));
    tunnel->remotePort = object.value(QStringLiteral("remotePort")).toInt(80);
    tunnel->enabled = object.value(QStringLiteral("enabled")).toBool(true);
    return true;
}

bool parseProfile(const QJsonValue &value, Profile *profile, int index, QString *error)
{
    if (!value.isObject()) {
        return fail(error, QStringLiteral("Profile #%1 must be an object.").arg(index + 1));
    }
    const QJsonObject object = value.toObject();
    profile->id = object.value(QStringLiteral("id")).toString();
    if (profile->id.isEmpty()) {
        profile->id = newId();
    }
    profile->name = object.value(QStringLiteral("name")).toString();
    profile->host = object.value(QStringLiteral("host")).toString();
    profile->port = object.value(QStringLiteral("port")).toInt(0);
    profile->user = object.value(QStringLiteral("user")).toString();
    profile->identityFile = object.value(QStringLiteral("identityFile")).toString();
    profile->askpass = object.value(QStringLiteral("askpass")).toBool(true);
    profile->acceptNewHostKeys =
        object.value(QStringLiteral("acceptNewHostKeys")).toBool(false);
    profile->autoConnect = object.value(QStringLiteral("autoConnect")).toBool(false);
    profile->autoRestart = object.value(QStringLiteral("autoRestart")).toBool(false);
    profile->maxRestarts = object.value(QStringLiteral("maxRestarts")).toInt(3);

    const QJsonValue tunnelsValue = object.value(QStringLiteral("tunnels"));
    if (!tunnelsValue.isUndefined() && !tunnelsValue.isNull()) {
        if (!tunnelsValue.isArray()) {
            return fail(error, QStringLiteral("Profile #%1: \"tunnels\" must be an array.").arg(index + 1));
        }
        const QJsonArray tunnels = tunnelsValue.toArray();
        for (int i = 0; i < tunnels.size(); ++i) {
            Tunnel tunnel;
            if (!parseTunnel(tunnels.at(i), &tunnel, i, error)) {
                return false;
            }
            profile->tunnels.append(tunnel);
        }
    }
    return true;
}

bool deserializeProfiles(const QByteArray &data, QList<Profile> *profiles, QString *error)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        return fail(error, QStringLiteral("Invalid JSON in profiles file at offset %1: %2")
                               .arg(parseError.offset)
                               .arg(parseError.errorString()));
    }
    if (!document.isObject()) {
        return fail(error, QStringLiteral("Profiles file must contain a JSON object."));
    }
    const QJsonObject root = document.object();
    const QJsonValue versionValue = root.value(QStringLiteral("version"));
    if (!versionValue.isDouble() || versionValue.toInt(-1) != kSchemaVersion) {
        return fail(error,
                    QStringLiteral("Unsupported profiles file version: expected %1.")
                        .arg(kSchemaVersion));
    }
    const QJsonValue profilesValue = root.value(QStringLiteral("profiles"));
    if (!profilesValue.isArray()) {
        return fail(error, QStringLiteral("Profiles file is missing the \"profiles\" array."));
    }
    const QJsonArray array = profilesValue.toArray();
    QList<Profile> result;
    result.reserve(array.size());
    for (int i = 0; i < array.size(); ++i) {
        Profile profile;
        if (!parseProfile(array.at(i), &profile, i, error)) {
            return false;
        }
        result.append(profile);
    }
    *profiles = result;
    return true;
}

} // namespace

ProfileStore::ProfileStore(QString filePath)
    : m_filePath(std::move(filePath))
{
}

QString ProfileStore::defaultFilePath()
{
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (configDir.isEmpty()) {
        configDir = QDir::homePath() + QStringLiteral("/.config");
    }
    return QDir(configDir).filePath(QStringLiteral("kstm-modern/profiles.json"));
}

LoadResult ProfileStore::load() const
{
    LoadResult result;
    QFile file(m_filePath);
    if (!file.exists()) {
        return result;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        result.error = QStringLiteral("Could not read %1: %2").arg(m_filePath, file.errorString());
        return result;
    }
    const QByteArray data = file.readAll();
    file.close();

    QList<Profile> profiles;
    QString error;
    if (!deserializeProfiles(data, &profiles, &error)) {
        result.error = error;
        return result;
    }
    result.profiles = profiles;
    return result;
}

bool ProfileStore::save(const QList<Profile> &profiles, QString *error) const
{
    const QFileInfo info(m_filePath);
    if (!QDir().mkpath(info.absolutePath())) {
        return fail(error,
                    QStringLiteral("Could not create configuration directory %1.")
                        .arg(info.absolutePath()));
    }

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        return fail(error,
                    QStringLiteral("Could not write %1: %2").arg(m_filePath, file.errorString()));
    }
    const QByteArray data = serializeProfiles(profiles);
    if (file.write(data) != data.size()) {
        file.cancelWriting();
        return fail(error,
                    QStringLiteral("Could not write %1: %2").arg(m_filePath, file.errorString()));
    }
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    if (!file.commit()) {
        return fail(error,
                    QStringLiteral("Could not commit %1: %2").arg(m_filePath, file.errorString()));
    }
    return true;
}

} // namespace kstm
