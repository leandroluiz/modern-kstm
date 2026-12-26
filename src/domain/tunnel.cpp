// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "domain/tunnel.h"

namespace kstm {

QString tunnelTypeToString(TunnelType type)
{
    switch (type) {
    case TunnelType::Local:
        return QStringLiteral("local");
    case TunnelType::Remote:
        return QStringLiteral("remote");
    case TunnelType::Dynamic:
        return QStringLiteral("dynamic");
    }
    return QStringLiteral("local");
}

std::optional<TunnelType> tunnelTypeFromString(const QString& value)
{
    if (value == QStringLiteral("local")) {
        return TunnelType::Local;
    }
    if (value == QStringLiteral("remote")) {
        return TunnelType::Remote;
    }
    if (value == QStringLiteral("dynamic")) {
        return TunnelType::Dynamic;
    }
    return std::nullopt;
}

} // namespace kstm
