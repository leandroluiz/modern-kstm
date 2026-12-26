// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ssh/commandbuilder.h"
#include "ssh/connectioncontroller.h"
#include "testhelpers.h"

#include <QSignalSpy>
#include <QTest>

using namespace kstm;
using namespace kstm::test;

namespace {

SshCommand dummyCommand()
{
    SshCommand cmd;
    cmd.program = QStringLiteral("ssh");
    cmd.arguments = {QStringLiteral("-N"), QStringLiteral("example.com")};
    return cmd;
}

ConnectionOptions options(bool autoRestart = false, int maxRestarts = 3)
{
    ConnectionOptions o;
    o.autoRestart = autoRestart;
    o.maxRestarts = maxRestarts;
    o.baseRestartDelayMs = 1000;
    o.maxRestartDelayMs = 60000;
    o.stopTimeoutMs = 5000;
    return o;
}

struct Fixture
{
    FakeScheduler scheduler;
    QList<FakeProcess*> processes;
    ConnectionController::ProcessFactory factory = [this]() -> std::unique_ptr<SshProcess> {
        auto process = std::make_unique<FakeProcess>();
        processes.append(process.get());
        return process;
    };

    FakeProcess* process(int index = -1) const
    {
        if (processes.isEmpty()) {
            return nullptr;
        }
        return index < 0 ? processes.last() : processes.at(index);
    }
};

} // namespace

class TestConnectionController : public QObject
{
    Q_OBJECT

  private slots:
    void connectTransitionsThroughConnectingToConnected();
    void unexpectedExitWithoutRestartEntersErrorWithStderrSummary();
    void autoRestartUsesExponentialBackoffAndStopsAtLimit();
    void manualDisconnectTerminatesAndWaitsForExit();
    void stopTimeoutKillsHangingProcess();
    void disconnectDuringRestartCancelsTimer();
    void failedToStartEntersError();
    void manualConnectResetsRestartCounter();
    void connectIsIgnoredWhileAlreadyActive();
    void stderrIsForwardedAndKeptInLog();
    void destructorStopsRunningProcess();
};

void TestConnectionController::connectTransitionsThroughConnectingToConnected()
{
    Fixture f;
    ConnectionController controller(f.factory, &f.scheduler);
    QSignalSpy stateSpy(&controller, &ConnectionController::stateChanged);

    QCOMPARE(controller.state(), ConnectionState::Disconnected);
    QVERIFY(controller.start(dummyCommand(), options()));
    QCOMPARE(controller.state(), ConnectionState::Connecting);
    QCOMPARE(f.process()->startCount, 1);
    QCOMPARE(f.process()->lastCommand.arguments, dummyCommand().arguments);
    QCOMPARE(f.process()->lastCommand.program, QStringLiteral("ssh"));

    f.process()->emitStarted();
    QCOMPARE(controller.state(), ConnectionState::Connected);
    QCOMPARE(stateSpy.size(), 2);
    QCOMPARE(stateSpy.at(0).at(0).value<ConnectionState>(), ConnectionState::Connecting);
    QCOMPARE(stateSpy.at(1).at(0).value<ConnectionState>(), ConnectionState::Connected);
}

void TestConnectionController::unexpectedExitWithoutRestartEntersErrorWithStderrSummary()
{
    Fixture f;
    ConnectionController controller(f.factory, &f.scheduler);
    QSignalSpy failureSpy(&controller, &ConnectionController::failure);

    QVERIFY(controller.start(dummyCommand(), options()));
    f.process()->emitStarted();
    f.process()->emitStderr(QStringLiteral("alice@example.com: Permission denied (publickey).\n"));
    f.process()->emitFinished(255);

    QCOMPARE(controller.state(), ConnectionState::Error);
    QCOMPARE(failureSpy.size(), 1);
    const QString message = failureSpy.first().first().toString();
    QVERIFY(message.contains(QStringLiteral("Permission denied")));
    QVERIFY(controller.log().join(QLatin1Char('\n')).contains(QStringLiteral("Permission denied")));
    QCOMPARE(f.scheduler.pendingCount(), 0);
}

void TestConnectionController::autoRestartUsesExponentialBackoffAndStopsAtLimit()
{
    Fixture f;
    ConnectionController controller(f.factory, &f.scheduler);
    QSignalSpy failureSpy(&controller, &ConnectionController::failure);

    QVERIFY(controller.start(dummyCommand(), options(true, 2)));
    f.process()->emitStarted();
    QCOMPARE(controller.state(), ConnectionState::Connected);

    // First failure: restart #1 after 1000 ms.
    f.process()->emitFinished(255);
    QCOMPARE(controller.state(), ConnectionState::Restarting);
    QCOMPARE(f.scheduler.pendingCount(), 1);
    QCOMPARE(f.scheduler.lastDelay(), 1000);
    f.scheduler.fireLast();
    QCOMPARE(controller.state(), ConnectionState::Connecting);
    QCOMPARE(f.processes.size(), 2);
    f.process(1)->emitStarted();
    QCOMPARE(controller.state(), ConnectionState::Connected);

    // Second failure: restart #2 after 2000 ms.
    f.process(1)->emitFinished(255);
    QCOMPARE(controller.state(), ConnectionState::Restarting);
    QCOMPARE(f.scheduler.lastDelay(), 2000);
    f.scheduler.fireLast();
    QCOMPARE(f.processes.size(), 3);
    f.process(2)->emitStarted();
    QCOMPARE(controller.state(), ConnectionState::Connected);

    // Third failure exhausts the limit.
    f.process(2)->emitFinished(255);
    QCOMPARE(controller.state(), ConnectionState::Error);
    QCOMPARE(f.scheduler.pendingCount(), 0);
    QCOMPARE(failureSpy.size(), 1);
}

void TestConnectionController::manualDisconnectTerminatesAndWaitsForExit()
{
    Fixture f;
    ConnectionController controller(f.factory, &f.scheduler);

    QVERIFY(controller.start(dummyCommand(), options()));
    f.process()->emitStarted();
    controller.disconnect();

    QCOMPARE(controller.state(), ConnectionState::Stopping);
    QCOMPARE(f.process()->terminateCount, 1);
    QCOMPARE(f.process()->killCount, 0);
    QCOMPARE(f.scheduler.pendingCount(), 1);
    QCOMPARE(f.scheduler.lastDelay(), 5000);

    f.process()->emitFinished(0);
    QCOMPARE(controller.state(), ConnectionState::Disconnected);
    QCOMPARE(f.scheduler.pendingCount(), 0);
}

void TestConnectionController::stopTimeoutKillsHangingProcess()
{
    Fixture f;
    ConnectionController controller(f.factory, &f.scheduler);

    QVERIFY(controller.start(dummyCommand(), options()));
    f.process()->emitStarted();
    controller.disconnect();
    QCOMPARE(controller.state(), ConnectionState::Stopping);

    f.scheduler.fireLast();
    QCOMPARE(f.process()->killCount, 1);
    QCOMPARE(controller.state(), ConnectionState::Stopping);

    f.process()->emitFinished(9, true);
    QCOMPARE(controller.state(), ConnectionState::Disconnected);
}

void TestConnectionController::disconnectDuringRestartCancelsTimer()
{
    Fixture f;
    ConnectionController controller(f.factory, &f.scheduler);

    QVERIFY(controller.start(dummyCommand(), options(true, 3)));
    f.process()->emitStarted();
    f.process()->emitFinished(255);
    QCOMPARE(controller.state(), ConnectionState::Restarting);
    QCOMPARE(f.scheduler.pendingCount(), 1);

    controller.disconnect();
    QCOMPARE(controller.state(), ConnectionState::Disconnected);
    QCOMPARE(f.scheduler.pendingCount(), 0);
    QCOMPARE(f.processes.size(), 1);
}

void TestConnectionController::failedToStartEntersError()
{
    Fixture f;
    ConnectionController controller(f.factory, &f.scheduler);
    QSignalSpy failureSpy(&controller, &ConnectionController::failure);

    QVERIFY(controller.start(dummyCommand(), options(true, 3)));
    f.process()->emitFailedToStart(QStringLiteral("ssh: No such file or directory"));

    QCOMPARE(controller.state(), ConnectionState::Error);
    QCOMPARE(failureSpy.size(), 1);
    QCOMPARE(failureSpy.first().first().toString(),
             QStringLiteral("ssh: No such file or directory"));
    QCOMPARE(f.scheduler.pendingCount(), 0);
}

void TestConnectionController::manualConnectResetsRestartCounter()
{
    Fixture f;
    ConnectionController controller(f.factory, &f.scheduler);

    QVERIFY(controller.start(dummyCommand(), options(true, 1)));
    f.process()->emitStarted();
    f.process()->emitFinished(255);
    QCOMPARE(f.scheduler.lastDelay(), 1000);
    f.scheduler.fireLast();
    f.process(1)->emitStarted();
    f.process(1)->emitFinished(255);
    QCOMPARE(controller.state(), ConnectionState::Error);

    // A new manual start starts from attempt 1 again.
    QVERIFY(controller.start(dummyCommand(), options(true, 1)));
    f.process()->emitStarted();
    f.process()->emitFinished(255);
    QCOMPARE(controller.state(), ConnectionState::Restarting);
    QCOMPARE(f.scheduler.lastDelay(), 1000);
}

void TestConnectionController::connectIsIgnoredWhileAlreadyActive()
{
    Fixture f;
    ConnectionController controller(f.factory, &f.scheduler);
    QVERIFY(controller.start(dummyCommand(), options()));
    f.process()->emitStarted();
    QVERIFY(!controller.start(dummyCommand(), options()));
    QCOMPARE(f.processes.size(), 1);
}

void TestConnectionController::stderrIsForwardedAndKeptInLog()
{
    Fixture f;
    ConnectionController controller(f.factory, &f.scheduler);
    QSignalSpy logSpy(&controller, &ConnectionController::logReceived);

    QVERIFY(controller.start(dummyCommand(), options()));
    f.process()->emitStderr(QStringLiteral("line one\n"));
    f.process()->emitStderr(QStringLiteral("line two\n"));

    QCOMPARE(logSpy.size(), 2);
    QCOMPARE(controller.log(),
             QStringList({QStringLiteral("line one\n"), QStringLiteral("line two\n")}));
}

void TestConnectionController::destructorStopsRunningProcess()
{
    Fixture f;
    FakeProcess* process = nullptr;
    {
        ConnectionController controller(f.factory, &f.scheduler);
        QVERIFY(controller.start(dummyCommand(), options()));
        f.process()->emitStarted();
        process = f.process();
    }
    QVERIFY(process->terminateCount + process->killCount >= 1);
}

QTEST_GUILESS_MAIN(TestConnectionController)
#include "test_connectioncontroller.moc"
