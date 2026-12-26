// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "domain/connectionstate.h"
#include "ssh/commandbuilder.h"
#include "ssh/process.h"
#include "ssh/scheduler.h"

#include <QObject>
#include <QStringList>
#include <functional>
#include <memory>

namespace kstm {

struct ConnectionOptions
{
    bool autoRestart = false;
    int maxRestarts = 3;
    int baseRestartDelayMs = 1000;
    int maxRestartDelayMs = 60000;
    int stopTimeoutMs = 5000;
};

class ConnectionController : public QObject
{
    Q_OBJECT
  public:
    using ProcessFactory = std::function<std::unique_ptr<SshProcess>()>;

    ConnectionController(ProcessFactory factory, Scheduler* scheduler, QObject* parent = nullptr);
    ~ConnectionController() override;

    bool start(const SshCommand& command, const ConnectionOptions& options = {});
    void disconnect();

    ConnectionState state() const
    {
        return m_state;
    }
    bool isActive() const;
    QStringList log() const
    {
        return m_log;
    }
    QString lastError() const
    {
        return m_lastError;
    }

  Q_SIGNALS:
    void stateChanged(kstm::ConnectionState state);
    void logReceived(const QString& text);
    void failure(const QString& message);

  private:
    void launch();
    void cleanupProcessLater();
    void cancelTokens();
    void setState(ConnectionState state);
    QString failureSummary(int exitCode) const;

    ProcessFactory m_factory;
    Scheduler* m_scheduler;
    std::unique_ptr<SshProcess> m_process;
    SshCommand m_command;
    ConnectionOptions m_options;
    ConnectionState m_state = ConnectionState::Disconnected;
    QStringList m_log;
    QString m_lastError;
    int m_attempts = 0;
    int m_restartToken = -1;
    int m_stopToken = -1;
};

} // namespace kstm
