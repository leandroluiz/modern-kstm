// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "domain/tunnel.h"

#include <QList>
#include <QString>

namespace kstm {

struct Profile {
    QString id;
    QString name;
    QString host;
    int port = 0; // 0 means: use the OpenSSH default / ~/.ssh/config
    QString user;
    QString identityFile;
    bool askpass = true;
    bool acceptNewHostKeys = false;
    bool autoConnect = false;
    bool autoRestart = false;
    int maxRestarts = 3;
    QList<Tunnel> tunnels;

    bool operator==(const Profile &other) const = default;
};

} // namespace kstm
