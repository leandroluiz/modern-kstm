// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ssh/connectioncontroller.h"

#include <QDebug>

namespace kstm {

ConnectionController::ConnectionController(ProcessFactory factory, Scheduler *scheduler,
                                           QObject *parent)
    : QObject(parent)
    , m_factory(std::move(factory))
    , m_scheduler(scheduler)
{
}

ConnectionController::~ConnectionController()
{
    cancelTokens();
    if (m_process) {
        m_process->disconnect(this);
        if (m_process->isRunning()) {
            m_process->terminate();
            m_process->kill();
        }
    }
}

bool ConnectionController::isActive() const
{
    return m_state == ConnectionState::Connecting || m_state == ConnectionState::Connected
        || m_state == ConnectionState::Restarting || m_state == ConnectionState::Stopping;
}

bool ConnectionController::start(const SshCommand &command, const ConnectionOptions &options)
{
    if (isActive()) {
        return false;
    }
    cancelTokens();
    cleanupProcessLater();

    m_command = command;
    m_options = options;
    m_attempts = 0;
    m_log.clear();
    m_lastError.clear();

    launch();
    return true;
}

void ConnectionController::launch()
{
    cleanupProcessLater();
    m_process = m_factory();
    SshProcess *process = m_process.get();
    if (!process) {
        m_lastError = tr("Could not create SSH process.");
        setState(ConnectionState::Error);
        Q_EMIT failure(m_lastError);
        return;
    }

    connect(process, &SshProcess::started, this, [this, process]() {
        if (m_process.get() != process) {
            return;
        }
        if (m_state == ConnectionState::Stopping) {
            process->terminate();
            return;
        }
        if (m_state == ConnectionState::Connecting) {
            setState(ConnectionState::Connected);
        }
    });

    connect(process, &SshProcess::standardError, this, [this, process](const QString &text) {
        if (m_process.get() != process || text.isEmpty()) {
            return;
        }
        m_log.append(text);
        constexpr int kMaxLogChunks = 200;
        while (m_log.size() > kMaxLogChunks) {
            m_log.removeFirst();
        }
        Q_EMIT logReceived(text);
    });

    connect(process, &SshProcess::failedToStart, this, [this, process](const QString &error) {
        if (m_process.get() != process) {
            return;
        }
        cleanupProcessLater();
        m_lastError = error;
        setState(ConnectionState::Error);
        Q_EMIT failure(error);
    });

    connect(process, &SshProcess::finished, this,
            [this, process](int exitCode, bool /*crashed*/) {
                if (m_process.get() != process) {
                    return;
                }
                const ConnectionState previousState = m_state;
                cleanupProcessLater();
                cancelTokens();

                if (previousState == ConnectionState::Stopping) {
                    setState(ConnectionState::Disconnected);
                    return;
                }

                const QString message = failureSummary(exitCode);
                m_lastError = message;

                if (m_options.autoRestart && m_attempts < m_options.maxRestarts) {
                    ++m_attempts;
                    int delay = qMax(0, m_options.baseRestartDelayMs);
                    for (int i = 1; i < m_attempts && delay < m_options.maxRestartDelayMs; ++i) {
                        if (delay > m_options.maxRestartDelayMs / 2) {
                            delay = m_options.maxRestartDelayMs;
                        } else {
                            delay *= 2;
                        }
                    }
                    delay = qMin(delay, qMax(0, m_options.maxRestartDelayMs));
                    setState(ConnectionState::Restarting);
                    m_restartToken = m_scheduler->schedule(delay, [this]() {
                        m_restartToken = -1;
                        if (m_state == ConnectionState::Restarting) {
                            launch();
                        }
                    });
                    return;
                }

                setState(ConnectionState::Error);
                Q_EMIT failure(message);
            });

    setState(ConnectionState::Connecting);
    process->start(m_command);
}

void ConnectionController::disconnect()
{
    if (m_state == ConnectionState::Disconnected) {
        return;
    }
    if (m_state == ConnectionState::Error) {
        cancelTokens();
        cleanupProcessLater();
        setState(ConnectionState::Disconnected);
        return;
    }
    if (m_state == ConnectionState::Restarting) {
        cancelTokens();
        cleanupProcessLater();
        setState(ConnectionState::Disconnected);
        return;
    }
    if (m_state == ConnectionState::Stopping) {
        return;
    }

    if (m_restartToken != -1) {
        m_scheduler->cancel(m_restartToken);
        m_restartToken = -1;
    }

    if (!m_process || !m_process->isRunning()) {
        cancelTokens();
        cleanupProcessLater();
        setState(ConnectionState::Disconnected);
        return;
    }

    setState(ConnectionState::Stopping);
    m_process->terminate();
    m_stopToken = m_scheduler->schedule(m_options.stopTimeoutMs, [this]() {
        m_stopToken = -1;
        if (m_state == ConnectionState::Stopping && m_process) {
            if (m_process->isRunning()) {
                m_process->kill();
            } else {
                cleanupProcessLater();
                setState(ConnectionState::Disconnected);
            }
        }
    });
}

void ConnectionController::cleanupProcessLater()
{
    if (!m_process) {
        return;
    }
    m_process->disconnect(this);
    SshProcess *process = m_process.release();
    if (process) {
        process->deleteLater();
    }
}

void ConnectionController::cancelTokens()
{
    if (m_restartToken != -1) {
        m_scheduler->cancel(m_restartToken);
        m_restartToken = -1;
    }
    if (m_stopToken != -1) {
        m_scheduler->cancel(m_stopToken);
        m_stopToken = -1;
    }
}

void ConnectionController::setState(ConnectionState state)
{
    if (m_state == state) {
        return;
    }
    m_state = state;
    Q_EMIT stateChanged(state);
}

QString ConnectionController::failureSummary(int exitCode) const
{
    QStringList lines;
    for (const QString &chunk : m_log) {
        const QStringList chunkLines = chunk.split(QLatin1Char('\n'));
        for (const QString &line : chunkLines) {
            const QString trimmed = line.trimmed();
            if (!trimmed.isEmpty()) {
                lines.append(trimmed);
            }
        }
    }
    while (lines.size() > 3) {
        lines.removeFirst();
    }
    if (!lines.isEmpty()) {
        return lines.join(QLatin1Char('\n')).right(1000);
    }
    return tr("SSH exited unexpectedly (exit code %1).").arg(exitCode);
}

} // namespace kstm
