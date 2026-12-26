// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "domain/profile.h"

#include <QList>
#include <QString>

namespace kstm {

struct LoadResult
{
    QList<Profile> profiles;
    QString error;

    bool isOk() const
    {
        return error.isEmpty();
    }
};

class ProfileStore
{
  public:
    explicit ProfileStore(QString filePath);

    static QString defaultFilePath();

    const QString& filePath() const
    {
        return m_filePath;
    }
    LoadResult load() const;
    bool save(const QList<Profile>& profiles, QString* error = nullptr) const;

  private:
    QString m_filePath;
};

} // namespace kstm
