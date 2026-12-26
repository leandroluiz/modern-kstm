// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QMetaType>
#include <QString>
#include <optional>

namespace kstm {

enum class TunnelType {
    Local,
    Remote,
    Dynamic,
};

QString tunnelTypeToString(TunnelType type);
std::optional<TunnelType> tunnelTypeFromString(const QString& value);

struct Tunnel
{
    QString id;
    QString name;
    TunnelType type = TunnelType::Local;
    QString bindAddress = QStringLiteral("127.0.0.1");
    int listenPort = 8080;
    QString remoteHost = QStringLiteral("localhost");
    int remotePort = 80;
    bool enabled = true;

    bool operator==(const Tunnel& other) const = default;
};

} // namespace kstm

Q_DECLARE_METATYPE(kstm::TunnelType)
