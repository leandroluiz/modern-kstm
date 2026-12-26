// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "domain/profile.h"
#include "ssh/commandbuilder.h"
#include "ssh/connectioncontroller.h"
#include "ssh/qprocesssshprocess.h"
#include "ssh/scheduler.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>

#include <memory>

using namespace kstm;

namespace {

quint16 freePort()
{
    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost, 0)) {
        return 0;
    }
    const quint16 port = server.serverPort();
    server.close();
    return port;
}

bool waitForConnect(QTcpSocket& socket, quint16 port, int timeoutMs = 8000)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        if (socket.state() == QAbstractSocket::UnconnectedState) {
            socket.connectToHost(QHostAddress::LocalHost, port);
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 30);
        if (socket.state() == QAbstractSocket::ConnectedState) {
            return true;
        }
        QTest::qWait(20);
    }
    return socket.state() == QAbstractSocket::ConnectedState;
}

bool waitForBytes(QTcpSocket& socket, qsizetype count, QByteArray* output = nullptr,
                  int timeoutMs = 8000)
{
    QByteArray buffer;
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 30);
        if (socket.bytesAvailable() > 0) {
            buffer.append(socket.readAll());
        }
        if (buffer.size() >= count) {
            if (output) {
                *output = buffer.left(count);
            }
            return true;
        }
        QTest::qWait(10);
    }
    return false;
}

bool exchangeEcho(QTcpSocket& socket, const QByteArray& payload)
{
    if (socket.write(payload) != payload.size()) {
        return false;
    }
    socket.flush();
    QByteArray response;
    if (!waitForBytes(socket, payload.size(), &response)) {
        return false;
    }
    return response == payload;
}

} // namespace

class TestSshdIntegration : public QObject
{
    Q_OBJECT

  private slots:
    void initTestCase();
    void cleanupTestCase();
    void localRemoteAndDynamicTunnelsWork();
    void controllerStopsProcessOnDisconnect();

  private:
    bool startSshd();
    SshCommand commandFor(const Profile& profile) const;

    QTemporaryDir m_dir;
    QProcess m_sshd;
    quint16 m_sshPort = 0;
    QString m_clientKey;
    QString m_knownHosts;
    QTcpServer m_echoServer;
    quint16 m_echoPort = 0;
};

void TestSshdIntegration::initTestCase()
{
    if (QStandardPaths::findExecutable(QStringLiteral("sshd")).isEmpty() ||
        QStandardPaths::findExecutable(QStringLiteral("ssh-keygen")).isEmpty()) {
        QSKIP("sshd and ssh-keygen are required for integration tests");
    }
    QVERIFY(m_dir.isValid());

    QVERIFY(m_echoServer.listen(QHostAddress::LocalHost, 0));
    m_echoPort = m_echoServer.serverPort();
    connect(&m_echoServer, &QTcpServer::newConnection, this, [this]() {
        while (QTcpSocket* client = m_echoServer.nextPendingConnection()) {
            connect(client, &QTcpSocket::readyRead, client,
                    [client]() { client->write(client->readAll()); });
            connect(client, &QTcpSocket::disconnected, client, &QObject::deleteLater);
        }
    });

    QVERIFY2(startSshd(), qPrintable(m_sshd.readAllStandardError()));
}

bool TestSshdIntegration::startSshd()
{
    const QString keygen = QStandardPaths::findExecutable(QStringLiteral("ssh-keygen"));
    const QString hostKey = m_dir.filePath(QStringLiteral("ssh_host_ed25519_key"));
    m_clientKey = m_dir.filePath(QStringLiteral("client_ed25519"));
    m_knownHosts = m_dir.filePath(QStringLiteral("known_hosts"));

    auto runKeygen = [&keygen](const QString& path) {
        QProcess process;
        process.start(keygen,
                      {QStringLiteral("-q"), QStringLiteral("-t"), QStringLiteral("ed25519"),
                       QStringLiteral("-N"), QString(), QStringLiteral("-f"), path});
        return process.waitForFinished(10000) && process.exitStatus() == QProcess::NormalExit &&
               process.exitCode() == 0;
    };
    if (!runKeygen(hostKey) || !runKeygen(m_clientKey)) {
        return false;
    }

    QFile clientPub(m_clientKey + QStringLiteral(".pub"));
    if (!clientPub.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray authorized = clientPub.readAll();
    const QString authorizedKeys = m_dir.filePath(QStringLiteral("authorized_keys"));
    QFile authorizedFile(authorizedKeys);
    if (!authorizedFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    authorizedFile.write(authorized);
    authorizedFile.close();
    authorizedFile.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);

    m_sshPort = freePort();
    if (m_sshPort == 0) {
        return false;
    }

    const QString configPath = m_dir.filePath(QStringLiteral("sshd_config"));
    QFile config(configPath);
    if (!config.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    const QString configText =
        QStringLiteral("Port %1\n"
                       "ListenAddress 127.0.0.1\n"
                       "HostKey %2\n"
                       "PidFile %3\n"
                       "AuthorizedKeysFile %4\n"
                       "PubkeyAuthentication yes\n"
                       "PasswordAuthentication no\n"
                       "KbdInteractiveAuthentication no\n"
                       "UsePAM yes\n"
                       "StrictModes no\n"
                       "PermitRootLogin yes\n"
                       "AllowTcpForwarding yes\n"
                       "GatewayPorts no\n"
                       "LogLevel ERROR\n")
            .arg(m_sshPort)
            .arg(hostKey, m_dir.filePath(QStringLiteral("sshd.pid")), authorizedKeys);
    config.write(configText.toUtf8());
    config.close();

    const QString sshd = QStandardPaths::findExecutable(QStringLiteral("sshd"));
    m_sshd.start(sshd,
                 {QStringLiteral("-D"), QStringLiteral("-e"), QStringLiteral("-f"), configPath});
    if (!m_sshd.waitForStarted(5000)) {
        return false;
    }

    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 5000) {
        if (m_sshd.state() == QProcess::NotRunning) {
            return false;
        }
        QTcpSocket probe;
        probe.connectToHost(QHostAddress::LocalHost, m_sshPort);
        if (probe.waitForConnected(100)) {
            probe.abort();
            return true;
        }
        QTest::qWait(50);
    }
    return false;
}

void TestSshdIntegration::cleanupTestCase()
{
    if (m_sshd.state() != QProcess::NotRunning) {
        m_sshd.terminate();
        if (!m_sshd.waitForFinished(2000)) {
            m_sshd.kill();
            m_sshd.waitForFinished(2000);
        }
    }
    m_echoServer.close();
}

SshCommand TestSshdIntegration::commandFor(const Profile& profile) const
{
    SshCommand command = buildSshCommand(profile, QString());
    // The host is always the last argument. Inject test-specific options before it.
    if (!command.arguments.isEmpty()) {
        const QString host = command.arguments.takeLast();
        command.arguments << QStringLiteral("-o")
                          << QStringLiteral("UserKnownHostsFile=%1").arg(m_knownHosts)
                          << QStringLiteral("-o") << QStringLiteral("StrictHostKeyChecking=no")
                          << QStringLiteral("-o") << QStringLiteral("IdentitiesOnly=yes")
                          << QStringLiteral("-o") << QStringLiteral("LogLevel=ERROR") << host;
    }
    return command;
}

void TestSshdIntegration::localRemoteAndDynamicTunnelsWork()
{
    const quint16 localPort = freePort();
    const quint16 remotePort = freePort();
    const quint16 dynamicPort = freePort();
    QVERIFY(localPort && remotePort && dynamicPort);

    Profile profile;
    profile.name = QStringLiteral("integration");
    profile.host = QStringLiteral("127.0.0.1");
    profile.port = static_cast<int>(m_sshPort);
    profile.user = QStringLiteral("root");
    profile.identityFile = m_clientKey;
    profile.askpass = false;

    Tunnel local;
    local.name = QStringLiteral("local");
    local.type = TunnelType::Local;
    local.bindAddress = QStringLiteral("127.0.0.1");
    local.listenPort = localPort;
    local.remoteHost = QStringLiteral("127.0.0.1");
    local.remotePort = m_echoPort;

    Tunnel remote;
    remote.name = QStringLiteral("remote");
    remote.type = TunnelType::Remote;
    remote.bindAddress = QStringLiteral("127.0.0.1");
    remote.listenPort = remotePort;
    remote.remoteHost = QStringLiteral("127.0.0.1");
    remote.remotePort = m_echoPort;

    Tunnel dynamic;
    dynamic.name = QStringLiteral("socks");
    dynamic.type = TunnelType::Dynamic;
    dynamic.bindAddress = QStringLiteral("127.0.0.1");
    dynamic.listenPort = dynamicPort;

    profile.tunnels = {local, remote, dynamic};

    QtScheduler scheduler;
    ConnectionController controller(
        []() -> std::unique_ptr<SshProcess> { return std::make_unique<QProcessSshProcess>(); },
        &scheduler);
    QSignalSpy states(&controller, &ConnectionController::stateChanged);
    QSignalSpy failures(&controller, &ConnectionController::failure);

    QVERIFY(controller.start(commandFor(profile)));
    QTRY_VERIFY_WITH_TIMEOUT(controller.state() == ConnectionState::Connected, 15000);
    QCOMPARE(failures.count(), 0);
    QVERIFY(states.count() >= 2);

    // Local forwarding (-L): localPort -> echo server.
    {
        QTcpSocket socket;
        if (!waitForConnect(socket, localPort)) {
            qWarning() << "state" << static_cast<int>(controller.state()) << "log"
                       << controller.log() << "failures" << failures;
        }
        QVERIFY(socket.state() == QAbstractSocket::ConnectedState);
        QVERIFY(exchangeEcho(socket, QByteArrayLiteral("local-tunnel")));
    }

    // Remote forwarding (-R): sshd side port -> echo server.
    {
        QTcpSocket socket;
        QVERIFY(waitForConnect(socket, remotePort));
        QVERIFY(exchangeEcho(socket, QByteArrayLiteral("remote-tunnel")));
    }

    // Dynamic forwarding (-D): SOCKS5 handshake and echo.
    {
        QTcpSocket socket;
        QVERIFY(waitForConnect(socket, dynamicPort));
        QByteArray greeting;
        socket.write(QByteArray::fromHex("050100"));
        socket.flush();
        QVERIFY(waitForBytes(socket, 2, &greeting));
        QCOMPARE(greeting, QByteArray::fromHex("0500"));

        QByteArray request;
        request.append(char(0x05));
        request.append(char(0x01));
        request.append(char(0x00));
        request.append(char(0x01));
        request.append(char(127));
        request.append(char(0));
        request.append(char(0));
        request.append(char(1));
        char portBytes[2];
        qToBigEndian(m_echoPort, portBytes);
        request.append(portBytes, 2);
        socket.write(request);
        socket.flush();
        QByteArray reply;
        QVERIFY(waitForBytes(socket, 10, &reply));
        QCOMPARE(reply.at(0), char(0x05));
        QCOMPARE(reply.at(1), char(0x00));
        QVERIFY(exchangeEcho(socket, QByteArrayLiteral("dynamic-tunnel")));
    }

    controller.disconnect();
    QTRY_VERIFY_WITH_TIMEOUT(controller.state() == ConnectionState::Disconnected, 10000);
}

void TestSshdIntegration::controllerStopsProcessOnDisconnect()
{
    const quint16 localPort = freePort();
    QVERIFY(localPort);

    Profile profile;
    profile.name = QStringLiteral("disconnect");
    profile.host = QStringLiteral("127.0.0.1");
    profile.port = static_cast<int>(m_sshPort);
    profile.user = QStringLiteral("root");
    profile.identityFile = m_clientKey;
    profile.askpass = false;
    Tunnel local;
    local.name = QStringLiteral("local");
    local.type = TunnelType::Local;
    local.bindAddress = QStringLiteral("127.0.0.1");
    local.listenPort = localPort;
    local.remoteHost = QStringLiteral("127.0.0.1");
    local.remotePort = m_echoPort;
    profile.tunnels = {local};

    QtScheduler scheduler;
    ConnectionController controller(
        []() -> std::unique_ptr<SshProcess> { return std::make_unique<QProcessSshProcess>(); },
        &scheduler);
    QVERIFY(controller.start(commandFor(profile)));
    QTRY_VERIFY_WITH_TIMEOUT(controller.state() == ConnectionState::Connected, 15000);

    {
        QTcpSocket socket;
        QVERIFY(waitForConnect(socket, localPort));
        QVERIFY(exchangeEcho(socket, QByteArrayLiteral("before-disconnect")));
    }

    controller.disconnect();
    QTRY_VERIFY_WITH_TIMEOUT(controller.state() == ConnectionState::Disconnected, 10000);

    // The forwarded port must no longer accept connections.
    QTcpSocket probe;
    probe.connectToHost(QHostAddress::LocalHost, localPort);
    QVERIFY(!probe.waitForConnected(500));
}

QTEST_GUILESS_MAIN(TestSshdIntegration)
#include "test_sshd_integration.moc"
