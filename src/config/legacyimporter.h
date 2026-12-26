// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "domain/profile.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

namespace kstm {

struct ImportResult
{
    QList<Profile> profiles;
    QStringList errors;

    bool isOk() const
    {
        return errors.isEmpty();
    }
};

class LegacyImporter
{
  public:
    static ImportResult fromKstmXml(const QByteArray& data);
    static ImportResult fromGstmXml(const QByteArray& data);
    static ImportResult fromFile(const QString& path);
    static ImportResult fromGstmDirectory(const QString& path);
};

} // namespace kstm
