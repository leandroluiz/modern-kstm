// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "domain/profile.h"
#include "ssh/commandbuilder.h"

#include <QDir>
#include <QTest>

using namespace kstm;

namespace {

Tunnel tunnel(const QString& id, TunnelType type, const QString& bind, int listenPort,
              const QString& remoteHost = QString(), int remotePort = 0, bool enabled = true)
{
    Tunnel t;
    t.id = id;
    t.name = id;
    t.type = type;
    t.bindAddress = bind;
    t.listenPort = listenPort;
    t.remoteHost = remoteHost;
    t.remotePort = remotePort;
    t.enabled = enabled;
    return t;
}

Profile baseProfile()
{
    Profile p;
    p.id = QStringLiteral("p1");
    p.name = QStringLiteral("Profile");
    p.host = QStringLiteral("example.com");
    return p;
}

int indexOfSequence(const QStringList& args, const QStringList& sequence)
{
    if (sequence.isEmpty() || sequence.size() > args.size()) {
        return -1;
    }
    for (int i = 0; i <= args.size() - sequence.size(); ++i) {
        bool match = true;
        for (int j = 0; j < sequence.size(); ++j) {
            if (args.at(i + j) != sequence.at(j)) {
                match = false;
                break;
            }
        }
        if (match) {
            return i;
        }
    }
    return -1;
}

} // namespace

class TestCommandBuilder : public QObject
{
    Q_OBJECT

  private slots:
    void buildsAllForwardTypes();
    void omitsOptionalConnectionArguments();
    void includesExplicitConnectionArguments();
    void expandsTildeInIdentityFile();
    void omitsDisabledTunnels();
    void formatsIpv6AndWildcardAddresses();
    void handlesAskpass();
    void disablesInteractivePromptsWhenAskpassIsUnavailable();
    void acceptNewHostKeysIsOptIn();
    void neverUsesGatewayPortsFlag();
    void displayStringQuotesArguments();
    void shellQuoteFormatting_data();
    void shellQuoteFormatting();
};

void TestCommandBuilder::buildsAllForwardTypes()
{
    Profile p = baseProfile();
    p.tunnels = {
        tunnel(QStringLiteral("l"), TunnelType::Local, QStringLiteral("127.0.0.1"), 8080,
               QStringLiteral("localhost"), 80),
        tunnel(QStringLiteral("r"), TunnelType::Remote, QStringLiteral("127.0.0.1"), 9000,
               QStringLiteral("internal"), 22),
        tunnel(QStringLiteral("d"), TunnelType::Dynamic, QStringLiteral("127.0.0.1"), 1080),
    };

    const SshCommand cmd = buildSshCommand(p);
    QCOMPARE(cmd.program, QStringLiteral("ssh"));
    QVERIFY(cmd.arguments.contains(QStringLiteral("-N")));
    QVERIFY(cmd.arguments.contains(QStringLiteral("-T")));
    QVERIFY(indexOfSequence(cmd.arguments, {QStringLiteral("-o"),
                                            QStringLiteral("ExitOnForwardFailure=yes")}) >= 0);
    QVERIFY(indexOfSequence(cmd.arguments, {QStringLiteral("-L"),
                                            QStringLiteral("127.0.0.1:8080:localhost:80")}) >= 0);
    QVERIFY(indexOfSequence(cmd.arguments, {QStringLiteral("-R"),
                                            QStringLiteral("127.0.0.1:9000:internal:22")}) >= 0);
    QVERIFY(indexOfSequence(cmd.arguments,
                            {QStringLiteral("-D"), QStringLiteral("127.0.0.1:1080")}) >= 0);
    QCOMPARE(cmd.arguments.last(), QStringLiteral("example.com"));
}

void TestCommandBuilder::omitsOptionalConnectionArguments()
{
    Profile p = baseProfile();
    p.tunnels = {tunnel(QStringLiteral("l"), TunnelType::Local, QStringLiteral("127.0.0.1"), 8080,
                        QStringLiteral("localhost"), 80)};

    const SshCommand cmd = buildSshCommand(p);
    QVERIFY(!cmd.arguments.contains(QStringLiteral("-p")));
    QVERIFY(!cmd.arguments.contains(QStringLiteral("-l")));
    QVERIFY(!cmd.arguments.contains(QStringLiteral("-i")));
}

void TestCommandBuilder::includesExplicitConnectionArguments()
{
    Profile p = baseProfile();
    p.port = 2222;
    p.user = QStringLiteral("alice");
    p.identityFile = QStringLiteral("/home/alice/.ssh/id_ed25519");
    p.tunnels = {tunnel(QStringLiteral("l"), TunnelType::Local, QStringLiteral("127.0.0.1"), 8080,
                        QStringLiteral("localhost"), 80)};

    const SshCommand cmd = buildSshCommand(p);
    QVERIFY(indexOfSequence(cmd.arguments, {QStringLiteral("-p"), QStringLiteral("2222")}) >= 0);
    QVERIFY(indexOfSequence(cmd.arguments, {QStringLiteral("-l"), QStringLiteral("alice")}) >= 0);
    QVERIFY(indexOfSequence(cmd.arguments, {QStringLiteral("-i"),
                                            QStringLiteral("/home/alice/.ssh/id_ed25519")}) >= 0);
}

void TestCommandBuilder::expandsTildeInIdentityFile()
{
    Profile p = baseProfile();
    p.identityFile = QStringLiteral("~/.ssh/id_ed25519");

    const SshCommand cmd = buildSshCommand(p);
    const int index = indexOfSequence(cmd.arguments, {QStringLiteral("-i")});
    QVERIFY(index >= 0);
    QCOMPARE(cmd.arguments.at(index + 1), QDir::homePath() + QStringLiteral("/.ssh/id_ed25519"));
}

void TestCommandBuilder::omitsDisabledTunnels()
{
    Profile p = baseProfile();
    p.tunnels = {
        tunnel(QStringLiteral("off"), TunnelType::Local, QStringLiteral("127.0.0.1"), 8080,
               QStringLiteral("localhost"), 80, false),
        tunnel(QStringLiteral("on"), TunnelType::Dynamic, QStringLiteral("127.0.0.1"), 1080),
    };

    const SshCommand cmd = buildSshCommand(p);
    QVERIFY(!cmd.arguments.join(QLatin1Char(' ')).contains(QStringLiteral("8080")));
    QVERIFY(cmd.arguments.contains(QStringLiteral("127.0.0.1:1080")));
}

void TestCommandBuilder::formatsIpv6AndWildcardAddresses()
{
    Profile p = baseProfile();
    p.tunnels = {
        tunnel(QStringLiteral("l"), TunnelType::Local, QStringLiteral("::1"), 8080,
               QStringLiteral("2001:db8::1"), 80),
        tunnel(QStringLiteral("r"), TunnelType::Remote, QStringLiteral("*"), 9000,
               QStringLiteral("localhost"), 22),
        tunnel(QStringLiteral("d"), TunnelType::Dynamic, QStringLiteral("::1"), 1080),
    };

    const SshCommand cmd = buildSshCommand(p);
    QVERIFY(indexOfSequence(cmd.arguments, {QStringLiteral("-L"),
                                            QStringLiteral("[::1]:8080:[2001:db8::1]:80")}) >= 0);
    QVERIFY(indexOfSequence(cmd.arguments,
                            {QStringLiteral("-R"), QStringLiteral("*:9000:localhost:22")}) >= 0);
    QVERIFY(indexOfSequence(cmd.arguments, {QStringLiteral("-D"), QStringLiteral("[::1]:1080")}) >=
            0);
}

void TestCommandBuilder::handlesAskpass()
{
    Profile p = baseProfile();
    p.askpass = true;
    p.tunnels = {
        tunnel(QStringLiteral("d"), TunnelType::Dynamic, QStringLiteral("127.0.0.1"), 1080)};

    const SshCommand cmd = buildSshCommand(p, QStringLiteral("/usr/bin/ksshaskpass"));
    QCOMPARE(cmd.environment.value(QStringLiteral("SSH_ASKPASS")),
             QStringLiteral("/usr/bin/ksshaskpass"));
    QCOMPARE(cmd.environment.value(QStringLiteral("SSH_ASKPASS_REQUIRE")), QStringLiteral("force"));
    QVERIFY(!cmd.arguments.contains(QStringLiteral("BatchMode=yes")));

    p.askpass = false;
    const SshCommand cmdNoAskpass = buildSshCommand(p, QStringLiteral("/usr/bin/ksshaskpass"));
    QVERIFY(cmdNoAskpass.environment.isEmpty());
    QVERIFY(indexOfSequence(cmdNoAskpass.arguments,
                            {QStringLiteral("-o"), QStringLiteral("BatchMode=yes")}) >= 0);
}

void TestCommandBuilder::disablesInteractivePromptsWhenAskpassIsUnavailable()
{
    Profile p = baseProfile();
    p.askpass = true;
    p.tunnels = {
        tunnel(QStringLiteral("d"), TunnelType::Dynamic, QStringLiteral("127.0.0.1"), 1080)};

    const SshCommand cmd = buildSshCommand(p, QString());
    QVERIFY(cmd.environment.isEmpty());
    QVERIFY(indexOfSequence(cmd.arguments,
                            {QStringLiteral("-o"), QStringLiteral("BatchMode=yes")}) >= 0);
}

void TestCommandBuilder::acceptNewHostKeysIsOptIn()
{
    Profile p = baseProfile();
    p.tunnels = {
        tunnel(QStringLiteral("d"), TunnelType::Dynamic, QStringLiteral("127.0.0.1"), 1080)};

    const SshCommand defaultCmd = buildSshCommand(p);
    QVERIFY(!defaultCmd.arguments.join(QLatin1Char(' '))
                 .contains(QStringLiteral("StrictHostKeyChecking")));

    p.acceptNewHostKeys = true;
    const SshCommand acceptNew = buildSshCommand(p);
    QVERIFY(indexOfSequence(
                acceptNew.arguments,
                {QStringLiteral("-o"), QStringLiteral("StrictHostKeyChecking=accept-new")}) >= 0);
}

void TestCommandBuilder::neverUsesGatewayPortsFlag()
{
    Profile p = baseProfile();
    p.tunnels = {tunnel(QStringLiteral("l"), TunnelType::Local, QStringLiteral("0.0.0.0"), 8080,
                        QStringLiteral("localhost"), 80)};
    const SshCommand cmd = buildSshCommand(p);
    QVERIFY(!cmd.arguments.contains(QStringLiteral("-g")));
    QVERIFY(!cmd.arguments.join(QLatin1Char(' ')).contains(QStringLiteral("GatewayPorts")));
}

void TestCommandBuilder::displayStringQuotesArguments()
{
    Profile p = baseProfile();
    p.user = QStringLiteral("alice");
    p.askpass = true;
    p.tunnels = {tunnel(QStringLiteral("l"), TunnelType::Local, QStringLiteral("127.0.0.1"), 8080,
                        QStringLiteral("localhost"), 80)};

    const SshCommand cmd = buildSshCommand(p, QStringLiteral("/usr/bin/ksshaskpass"));
    const QString display = cmd.displayString();
    QVERIFY(display.startsWith(QStringLiteral("SSH_ASKPASS=/usr/bin/ksshaskpass")));
    QVERIFY(display.contains(QStringLiteral("SSH_ASKPASS_REQUIRE=force")));
    QVERIFY(display.contains(QStringLiteral(" ssh -N -T")));
    QVERIFY(display.contains(QStringLiteral("-L 127.0.0.1:8080:localhost:80")));
    QVERIFY(display.endsWith(QStringLiteral(" example.com")));
}

void TestCommandBuilder::shellQuoteFormatting_data()
{
    QTest::addColumn<QString>("input");
    QTest::addColumn<QString>("expected");
    QTest::newRow("simple") << QStringLiteral("abc-123_./:@%+=,")
                            << QStringLiteral("abc-123_./:@%+=,");
    QTest::newRow("space") << QStringLiteral("a b") << QStringLiteral("'a b'");
    QTest::newRow("quote") << QStringLiteral("it's") << QStringLiteral("'it'\\''s'");
    QTest::newRow("empty") << QString() << QStringLiteral("''");
}

void TestCommandBuilder::shellQuoteFormatting()
{
    QFETCH(QString, input);
    QFETCH(QString, expected);
    QCOMPARE(shellQuote(input), expected);
}

QTEST_GUILESS_MAIN(TestCommandBuilder)
#include "test_commandbuilder.moc"
