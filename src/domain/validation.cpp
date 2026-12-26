// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "domain/validation.h"

#include <QHash>
#include <QHostAddress>
#include <QRegularExpression>

namespace kstm {

namespace {

bool hasWhitespaceOrControl(const QString& value)
{
    for (const QChar ch : value) {
        if (ch.isSpace() || ch.category() == QChar::Other_Control) {
            return true;
        }
    }
    return false;
}

bool isValidHostToken(const QString& value, bool allowAt)
{
    if (value.isEmpty() || value.startsWith(QLatin1Char('-')) || hasWhitespaceOrControl(value)) {
        return false;
    }
    if (!allowAt && value.contains(QLatin1Char('@'))) {
        return false;
    }
    return true;
}

bool isValidBindAddress(const QString& value)
{
    if (value.isEmpty() || hasWhitespaceOrControl(value) || value.contains(QLatin1Char('/'))) {
        return false;
    }
    if (value == QStringLiteral("*") || value == QStringLiteral("localhost")) {
        return true;
    }
    QHostAddress address;
    if (address.setAddress(value)) {
        return true;
    }
    static const QRegularExpression hostname(
        QStringLiteral("^[A-Za-z0-9]([A-Za-z0-9.-]*[A-Za-z0-9])?$"));
    return hostname.match(value).hasMatch();
}

bool isLoopbackBindAddress(const QString& value)
{
    if (value == QStringLiteral("localhost")) {
        return true;
    }
    QHostAddress address;
    if (address.setAddress(value)) {
        return address.isLoopback();
    }
    return false;
}

QString tunnelPrefix(const Tunnel& tunnel)
{
    const QString name = tunnel.name.trimmed();
    if (name.isEmpty()) {
        return QStringLiteral("Tunnel: ");
    }
    return QStringLiteral("Tunnel \"%1\": ").arg(name);
}

bool needsRemoteDestination(TunnelType type)
{
    return type == TunnelType::Local || type == TunnelType::Remote;
}

} // namespace

ValidationResult validateTunnel(const Tunnel& tunnel)
{
    ValidationResult result;
    const QString prefix = tunnelPrefix(tunnel);

    if (tunnel.name.trimmed().isEmpty()) {
        result.errors.append(prefix + QStringLiteral("name is required."));
    }

    if (tunnel.listenPort < 1 || tunnel.listenPort > 65535) {
        result.errors.append(prefix + QStringLiteral("listen port must be between 1 and 65535."));
    }

    if (tunnel.bindAddress.trimmed().isEmpty()) {
        result.errors.append(prefix + QStringLiteral("bind address is required."));
    } else if (!isValidBindAddress(tunnel.bindAddress.trimmed())) {
        result.errors.append(prefix +
                             QStringLiteral("bind address is not a valid IP address or hostname."));
    }

    if (needsRemoteDestination(tunnel.type)) {
        if (!isValidHostToken(tunnel.remoteHost.trimmed(), false)) {
            result.errors.append(prefix +
                                 QStringLiteral("destination host must be a valid hostname or IP "
                                                "address without whitespace or user@."));
        }
        if (tunnel.remotePort < 1 || tunnel.remotePort > 65535) {
            result.errors.append(prefix +
                                 QStringLiteral("destination port must be between 1 and 65535."));
        }
    }

    const bool bindValid =
        !tunnel.bindAddress.trimmed().isEmpty() && isValidBindAddress(tunnel.bindAddress.trimmed());
    if (bindValid) {
        if (!isLoopbackBindAddress(tunnel.bindAddress.trimmed())) {
            result.warnings.append(
                prefix + QStringLiteral("listening on %1 may expose the tunnel to other machines.")
                             .arg(tunnel.bindAddress.trimmed()));
        }
        if (tunnel.listenPort > 0 && tunnel.listenPort < 1024) {
            result.warnings.append(
                prefix + QStringLiteral("ports below 1024 may require elevated privileges."));
        }
    }

    return result;
}

ValidationResult validateProfile(const Profile& profile)
{
    ValidationResult result;
    if (profile.name.trimmed().isEmpty()) {
        result.errors.append(QStringLiteral("Profile name is required."));
    }

    const QString host = profile.host.trimmed();
    if (host.isEmpty()) {
        result.errors.append(QStringLiteral("Host is required."));
    } else if (!isValidHostToken(host, false)) {
        result.errors.append(
            QStringLiteral("Host must be a hostname or IP address without user@, whitespace, "
                           "control characters, or a leading '-'."));
    }

    if (!profile.user.isEmpty()) {
        const QString user = profile.user.trimmed();
        if (user.startsWith(QLatin1Char('-')) || hasWhitespaceOrControl(user) ||
            user.contains(QLatin1Char('@'))) {
            result.errors.append(
                QStringLiteral("User must not contain whitespace, @, control characters, or start "
                               "with '-'."));
        }
    }

    if (profile.port < 0 || profile.port > 65535) {
        result.errors.append(
            QStringLiteral("Port must be between 1 and 65535, or 0 to use the SSH default."));
    }

    if (profile.maxRestarts < 0 || profile.maxRestarts > 100) {
        result.errors.append(QStringLiteral("Max restarts must be between 0 and 100."));
    }

    if (profile.identityFile.contains(QLatin1Char('\n')) ||
        profile.identityFile.contains(QLatin1Char('\r'))) {
        result.errors.append(QStringLiteral("Identity file must not contain line breaks."));
    }

    QHash<QString, QString> localEndpoints;
    QHash<QString, QString> remoteEndpoints;
    int enabledCount = 0;

    for (const Tunnel& tunnel : profile.tunnels) {
        const ValidationResult tunnelResult = validateTunnel(tunnel);
        const QString prefix = tunnelPrefix(tunnel);
        for (const QString& error : tunnelResult.errors) {
            result.errors.append(prefix + error.mid(prefix.size()));
        }
        for (const QString& warning : tunnelResult.warnings) {
            result.warnings.append(prefix + warning.mid(prefix.size()));
        }

        if (!tunnel.enabled) {
            continue;
        }
        ++enabledCount;

        const QString endpoint = QStringLiteral("%1:%2")
                                     .arg(tunnel.bindAddress.trimmed().toLower())
                                     .arg(tunnel.listenPort);
        const bool isRemote = tunnel.type == TunnelType::Remote;
        auto& registry = isRemote ? remoteEndpoints : localEndpoints;
        const auto existing = registry.constFind(endpoint);
        if (existing != registry.cend()) {
            result.errors.append(prefix +
                                 QStringLiteral("listen endpoint %1 is already used by tunnel "
                                                "\"%2\".")
                                     .arg(endpoint, existing.value()));
        } else {
            registry.insert(endpoint, tunnel.name.trimmed());
        }
    }

    if (enabledCount == 0) {
        result.warnings.append(QStringLiteral("Profile has no enabled tunnels."));
    }

    return result;
}

} // namespace kstm
