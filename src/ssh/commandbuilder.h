// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "domain/profile.h"

#include <QMap>
#include <QString>
#include <QStringList>

namespace kstm {

struct SshCommand
{
    QString program = QStringLiteral("ssh");
    QStringList arguments;
    QMap<QString, QString> environment;

    QString displayString() const;
};

SshCommand buildSshCommand(const Profile& profile, const QString& askpassPath = QString());
QString shellQuote(const QString& value);
QString formatForwardHost(const QString& host);

} // namespace kstm
