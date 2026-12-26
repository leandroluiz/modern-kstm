// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QMetaType>

namespace kstm {

enum class ConnectionState {
    Disconnected,
    Connecting,
    Connected,
    Restarting,
    Stopping,
    Error,
};

} // namespace kstm

Q_DECLARE_METATYPE(kstm::ConnectionState)
