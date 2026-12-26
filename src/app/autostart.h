// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

namespace kstm {

class AutostartManager
{
  public:
    explicit AutostartManager(QString filePath = defaultFilePath());

    static QString defaultFilePath();

    bool isEnabled() const;
    bool setEnabled(bool enabled, QString* error = nullptr) const;

  private:
    QString m_filePath;
};

} // namespace kstm
