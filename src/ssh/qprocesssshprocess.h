// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ssh/process.h"

#include <QProcess>

namespace kstm {

class QProcessSshProcess : public SshProcess
{
    Q_OBJECT
  public:
    explicit QProcessSshProcess(QObject* parent = nullptr);
    ~QProcessSshProcess() override;

    void start(const SshCommand& command) override;
    void terminate() override;
    void kill() override;
    bool isRunning() const override;

  private:
    QProcess m_process;
};

} // namespace kstm
