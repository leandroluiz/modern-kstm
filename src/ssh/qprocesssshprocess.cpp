// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ssh/qprocesssshprocess.h"

#include <QProcessEnvironment>

#ifdef Q_OS_LINUX
#include <csignal>
#include <sys/prctl.h>
#endif

namespace kstm {

QProcessSshProcess::QProcessSshProcess(QObject* parent) : SshProcess(parent)
{
    connect(&m_process, &QProcess::started, this, &SshProcess::started);
    connect(&m_process, &QProcess::readyReadStandardError, this, [this]() {
        const QByteArray data = m_process.readAllStandardError();
        if (!data.isEmpty()) {
            Q_EMIT standardError(QString::fromLocal8Bit(data));
        }
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            Q_EMIT failedToStart(m_process.errorString());
        }
    });
    connect(&m_process, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus status) {
                const QByteArray remaining = m_process.readAllStandardError();
                if (!remaining.isEmpty()) {
                    Q_EMIT standardError(QString::fromLocal8Bit(remaining));
                }
                Q_EMIT finished(exitCode, status == QProcess::CrashExit);
            });
}

QProcessSshProcess::~QProcessSshProcess()
{
    if (m_process.state() != QProcess::NotRunning) {
        m_process.terminate();
        if (!m_process.waitForFinished(1000)) {
            m_process.kill();
            m_process.waitForFinished(500);
        }
    }
}

void QProcessSshProcess::start(const SshCommand& command)
{
    m_process.setProgram(command.program);
    m_process.setArguments(command.arguments);
    m_process.setStandardInputFile(QProcess::nullDevice());
    m_process.setProcessChannelMode(QProcess::SeparateChannels);

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    for (auto it = command.environment.cbegin(); it != command.environment.cend(); ++it) {
        environment.insert(it.key(), it.value());
    }
    m_process.setProcessEnvironment(environment);

#ifdef Q_OS_LINUX
    // Do not leave orphaned ssh processes behind if the GUI crashes.
    m_process.setChildProcessModifier([]() { ::prctl(PR_SET_PDEATHSIG, SIGTERM); });
#endif

    m_process.start();
}

void QProcessSshProcess::terminate()
{
    if (m_process.state() != QProcess::NotRunning) {
        m_process.terminate();
    }
}

void QProcessSshProcess::kill()
{
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
    }
}

bool QProcessSshProcess::isRunning() const
{
    return m_process.state() != QProcess::NotRunning;
}

} // namespace kstm
