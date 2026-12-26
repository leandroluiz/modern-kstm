// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ssh/commandbuilder.h"

#include <QDir>
#include <QRegularExpression>

namespace kstm {

QString shellQuote(const QString& value)
{
    static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9_@%+=:,./-]+$"));
    if (!value.isEmpty() && safe.match(value).hasMatch()) {
        return value;
    }
    QString escaped = value;
    escaped.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QLatin1Char('\'') + escaped + QLatin1Char('\'');
}

QString formatForwardHost(const QString& host)
{
    if (host.contains(QLatin1Char(':')) && !host.startsWith(QLatin1Char('['))) {
        return QLatin1Char('[') + host + QLatin1Char(']');
    }
    return host;
}

namespace {

QString expandTilde(const QString& path)
{
    const QString trimmed = path.trimmed();
    if (trimmed == QStringLiteral("~")) {
        return QDir::homePath();
    }
    if (trimmed.startsWith(QStringLiteral("~/"))) {
        return QDir::home().filePath(trimmed.mid(2));
    }
    return trimmed;
}

} // namespace

SshCommand buildSshCommand(const Profile& profile, const QString& askpassPath)
{
    SshCommand command;
    command.program = QStringLiteral("ssh");

    QStringList& args = command.arguments;
    args << QStringLiteral("-N") << QStringLiteral("-T");
    args << QStringLiteral("-o") << QStringLiteral("ExitOnForwardFailure=yes");
    args << QStringLiteral("-o") << QStringLiteral("ConnectTimeout=10");
    args << QStringLiteral("-o") << QStringLiteral("ServerAliveInterval=30");
    args << QStringLiteral("-o") << QStringLiteral("ServerAliveCountMax=3");

    if (profile.acceptNewHostKeys) {
        args << QStringLiteral("-o") << QStringLiteral("StrictHostKeyChecking=accept-new");
    }

    const bool useAskpass = profile.askpass && !askpassPath.isEmpty();
    if (useAskpass) {
        command.environment.insert(QStringLiteral("SSH_ASKPASS"), askpassPath);
        command.environment.insert(QStringLiteral("SSH_ASKPASS_REQUIRE"), QStringLiteral("force"));
        args << QStringLiteral("-o") << QStringLiteral("NumberOfPasswordPrompts=1");
    } else {
        args << QStringLiteral("-o") << QStringLiteral("BatchMode=yes");
    }

    if (profile.port > 0) {
        args << QStringLiteral("-p") << QString::number(profile.port);
    }
    if (!profile.user.trimmed().isEmpty()) {
        args << QStringLiteral("-l") << profile.user.trimmed();
    }
    if (!profile.identityFile.trimmed().isEmpty()) {
        args << QStringLiteral("-i") << expandTilde(profile.identityFile);
    }

    for (const Tunnel& tunnel : profile.tunnels) {
        if (!tunnel.enabled) {
            continue;
        }
        const QString bind = formatForwardHost(tunnel.bindAddress.trimmed());
        switch (tunnel.type) {
        case TunnelType::Local:
        case TunnelType::Remote: {
            const QString option =
                tunnel.type == TunnelType::Local ? QStringLiteral("-L") : QStringLiteral("-R");
            const QString specification = QStringLiteral("%1:%2:%3:%4")
                                              .arg(bind)
                                              .arg(tunnel.listenPort)
                                              .arg(formatForwardHost(tunnel.remoteHost.trimmed()))
                                              .arg(tunnel.remotePort);
            args << option << specification;
            break;
        }
        case TunnelType::Dynamic:
            args << QStringLiteral("-D")
                 << QStringLiteral("%1:%2").arg(bind).arg(tunnel.listenPort);
            break;
        }
    }

    // The destination must be the last argument. Host validation rejects values starting with '-'.
    args << profile.host.trimmed();
    return command;
}

QString SshCommand::displayString() const
{
    QStringList parts;
    for (auto it = environment.cbegin(); it != environment.cend(); ++it) {
        parts << shellQuote(it.key()) + QLatin1Char('=') + shellQuote(it.value());
    }
    parts << shellQuote(program);
    for (const QString& argument : arguments) {
        parts << shellQuote(argument);
    }
    return parts.join(QLatin1Char(' '));
}

} // namespace kstm
