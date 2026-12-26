// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "domain/connectionstate.h"
#include "domain/tunnel.h"

#include <QIcon>
#include <QString>

namespace kstm::ui {

QString stateDisplayName(ConnectionState state);
QIcon stateIcon(ConnectionState state);
QString tunnelTypeDisplayName(TunnelType type);
QIcon appIcon();

} // namespace kstm::ui
