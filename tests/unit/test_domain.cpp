// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "domain/profile.h"
#include "domain/tunnel.h"
#include "domain/validation.h"

#include <QTest>

using namespace kstm;

namespace {

Tunnel localTunnel(const QString& id = QStringLiteral("t1"), int port = 8080)
{
    Tunnel t;
    t.id = id;
    t.name = QStringLiteral("Web");
    t.type = TunnelType::Local;
    t.bindAddress = QStringLiteral("127.0.0.1");
    t.listenPort = port;
    t.remoteHost = QStringLiteral("localhost");
    t.remotePort = 80;
    return t;
}

Profile validProfile()
{
    Profile p;
    p.id = QStringLiteral("p1");
    p.name = QStringLiteral("Server");
    p.host = QStringLiteral("example.com");
    p.port = 22;
    p.user = QStringLiteral("alice");
    p.tunnels.append(localTunnel());
    return p;
}

} // namespace

class TestDomain : public QObject
{
    Q_OBJECT

  private slots:
    void validProfileHasNoIssues();
    void requiresNameAndHost();
    void rejectsInvalidHost_data();
    void rejectsInvalidHost();
    void rejectsInvalidUser();
    void validatesPorts_data();
    void validatesPorts();
    void validatesRestartLimit();
    void validatesTunnelFields();
    void dynamicIgnoresRemoteDestination();
    void rejectsDuplicateLocalEndpoints();
    void allowsSamePortForLocalAndRemote();
    void warnsAboutNonLoopbackBind();
    void warnsAboutPrivilegedPort();
    void warnsWhenNoTunnelEnabled();
    void disabledTunnelStillNeedsValidName();
    void emptyOptionalFieldsAreAllowed();
};

void TestDomain::validProfileHasNoIssues()
{
    const ValidationResult r = validateProfile(validProfile());
    QVERIFY2(r.errors.isEmpty(), qPrintable(r.errors.join(QLatin1Char('\n'))));
    QVERIFY(r.warnings.isEmpty());
    QVERIFY(r.isValid());
}

void TestDomain::requiresNameAndHost()
{
    Profile p = validProfile();
    p.name = QStringLiteral("   ");
    p.host = QString();
    const ValidationResult r = validateProfile(p);
    QCOMPARE(r.errors.size(), 2);
    QVERIFY(r.errors.join(QLatin1Char('\n')).contains(QStringLiteral("name"), Qt::CaseInsensitive));
    QVERIFY(r.errors.join(QLatin1Char('\n')).contains(QStringLiteral("host"), Qt::CaseInsensitive));
    QVERIFY(!r.isValid());
}

void TestDomain::rejectsInvalidHost_data()
{
    QTest::addColumn<QString>("host");
    QTest::newRow("whitespace") << QStringLiteral("bad host");
    QTest::newRow("leading-dash") << QStringLiteral("-oProxyCommand=evil");
    QTest::newRow("user-at") << QStringLiteral("user@host");
    QTest::newRow("newline") << QStringLiteral("host\nnext");
}

void TestDomain::rejectsInvalidHost()
{
    QFETCH(QString, host);
    Profile p = validProfile();
    p.host = host;
    const ValidationResult r = validateProfile(p);
    QVERIFY(!r.isValid());
    QVERIFY(r.errors.join(QLatin1Char('\n')).contains(QStringLiteral("Host")));
}

void TestDomain::rejectsInvalidUser()
{
    Profile p = validProfile();
    p.user = QStringLiteral("bad user");
    QVERIFY(!validateProfile(p).isValid());

    p.user = QStringLiteral("-oProxyCommand=evil");
    QVERIFY(!validateProfile(p).isValid());
}

void TestDomain::validatesPorts_data()
{
    QTest::addColumn<int>("port");
    QTest::addColumn<bool>("valid");
    QTest::newRow("default") << 0 << true;
    QTest::newRow("lowest") << 1 << true;
    QTest::newRow("highest") << 65535 << true;
    QTest::newRow("negative") << -1 << false;
    QTest::newRow("too-high") << 65536 << false;
}

void TestDomain::validatesPorts()
{
    QFETCH(int, port);
    QFETCH(bool, valid);
    Profile p = validProfile();
    p.port = port;
    QCOMPARE(validateProfile(p).isValid(), valid);
}

void TestDomain::validatesRestartLimit()
{
    Profile p = validProfile();
    p.maxRestarts = -1;
    QVERIFY(!validateProfile(p).isValid());
    p.maxRestarts = 101;
    QVERIFY(!validateProfile(p).isValid());
    p.maxRestarts = 100;
    QVERIFY(validateProfile(p).isValid());
}

void TestDomain::validatesTunnelFields()
{
    Profile p = validProfile();
    Tunnel t = localTunnel();
    t.listenPort = 0;
    p.tunnels = {t};
    QVERIFY(!validateProfile(p).isValid());

    t = localTunnel();
    t.remoteHost = QStringLiteral("bad host");
    p.tunnels = {t};
    QVERIFY(!validateProfile(p).isValid());

    t = localTunnel();
    t.remotePort = 0;
    p.tunnels = {t};
    QVERIFY(!validateProfile(p).isValid());

    t = localTunnel();
    t.bindAddress = QStringLiteral("not an address");
    p.tunnels = {t};
    QVERIFY(!validateProfile(p).isValid());

    t = localTunnel();
    t.name = QString();
    p.tunnels = {t};
    QVERIFY(!validateProfile(p).isValid());
}

void TestDomain::dynamicIgnoresRemoteDestination()
{
    Profile p = validProfile();
    Tunnel t = localTunnel();
    t.type = TunnelType::Dynamic;
    t.remoteHost.clear();
    t.remotePort = 0;
    p.tunnels = {t};
    const ValidationResult r = validateProfile(p);
    QVERIFY2(r.isValid(), qPrintable(r.errors.join(QLatin1Char('\n'))));
}

void TestDomain::rejectsDuplicateLocalEndpoints()
{
    Profile p = validProfile();
    Tunnel other = localTunnel(QStringLiteral("t2"), 8080);
    other.name = QStringLiteral("Other");
    other.type = TunnelType::Dynamic;
    p.tunnels = {localTunnel(), other};
    const ValidationResult r = validateProfile(p);
    QVERIFY(!r.isValid());
    QVERIFY(r.errors.join(QLatin1Char('\n')).contains(QStringLiteral("already used")));
}

void TestDomain::allowsSamePortForLocalAndRemote()
{
    Profile p = validProfile();
    Tunnel remote = localTunnel(QStringLiteral("t2"), 8080);
    remote.name = QStringLiteral("Remote");
    remote.type = TunnelType::Remote;
    p.tunnels = {localTunnel(), remote};
    QVERIFY(validateProfile(p).isValid());
}

void TestDomain::warnsAboutNonLoopbackBind()
{
    Profile p = validProfile();
    Tunnel t = localTunnel();
    t.bindAddress = QStringLiteral("0.0.0.0");
    p.tunnels = {t};
    const ValidationResult r = validateProfile(p);
    QVERIFY(r.isValid());
    QCOMPARE(r.warnings.size(), 1);
    QVERIFY(r.warnings.first().contains(QStringLiteral("0.0.0.0")));

    t.bindAddress = QStringLiteral("::");
    p.tunnels = {t};
    QCOMPARE(validateProfile(p).warnings.size(), 1);

    t.bindAddress = QStringLiteral("localhost");
    p.tunnels = {t};
    QVERIFY(validateProfile(p).warnings.isEmpty());

    t.bindAddress = QStringLiteral("::1");
    p.tunnels = {t};
    QVERIFY(validateProfile(p).warnings.isEmpty());
}

void TestDomain::warnsAboutPrivilegedPort()
{
    Profile p = validProfile();
    p.tunnels = {localTunnel(QStringLiteral("t1"), 80)};
    const ValidationResult r = validateProfile(p);
    QVERIFY(r.isValid());
    QCOMPARE(r.warnings.size(), 1);
    QVERIFY(r.warnings.first().contains(QStringLiteral("1024")));
}

void TestDomain::warnsWhenNoTunnelEnabled()
{
    Profile p = validProfile();
    p.tunnels.clear();
    const ValidationResult r = validateProfile(p);
    QVERIFY(r.isValid());
    QCOMPARE(r.warnings.size(), 1);
    QVERIFY(r.warnings.first().contains(QStringLiteral("tunnel"), Qt::CaseInsensitive));
}

void TestDomain::disabledTunnelStillNeedsValidName()
{
    Profile p = validProfile();
    Tunnel t = localTunnel();
    t.enabled = false;
    t.name.clear();
    p.tunnels = {t};
    QVERIFY(!validateProfile(p).isValid());
}

void TestDomain::emptyOptionalFieldsAreAllowed()
{
    Profile p;
    p.name = QStringLiteral("Alias");
    p.host = QStringLiteral("my-ssh-alias");
    p.tunnels = {localTunnel()};
    const ValidationResult r = validateProfile(p);
    QVERIFY2(r.isValid(), qPrintable(r.errors.join(QLatin1Char('\n'))));
}

QTEST_GUILESS_MAIN(TestDomain)
#include "test_domain.moc"
