// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "domain/profile.h"
#include "domain/tunnel.h"

#include <QStringList>

namespace kstm {

struct ValidationResult
{
    QStringList errors;
    QStringList warnings;

    bool isValid() const
    {
        return errors.isEmpty();
    }
};

ValidationResult validateTunnel(const Tunnel& tunnel);
ValidationResult validateProfile(const Profile& profile);

} // namespace kstm
