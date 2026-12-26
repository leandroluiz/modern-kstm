// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ssh/commandbuilder.h"

#include <QObject>

namespace kstm {

class SshProcess : public QObject
{
    Q_OBJECT
  public:
    explicit SshProcess(QObject* parent = nullptr);
    ~SshProcess() override;

    virtual void start(const SshCommand& command) = 0;
    virtual void terminate() = 0;
    virtual void kill() = 0;
    virtual bool isRunning() const = 0;

  Q_SIGNALS:
    void started();
    void finished(int exitCode, bool crashed);
    void failedToStart(const QString& error);
    void standardError(const QString& text);
};

} // namespace kstm
