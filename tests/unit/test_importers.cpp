// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "config/legacyimporter.h"
#include "domain/tunnel.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace kstm;

namespace {

const QByteArray kstmXml = R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE kstm>
<kstm>
  <connection alias="Web" allowRemote="true" hostname="example.com" port="2222" username="alice">
    <tunnel alias="HTTP" connectionType="0" hostname="localhost" port="8080" toPort="80"/>
    <tunnel alias="SOCKS" connectionType="2" hostname="ignored" port="1080" toPort="0"/>
    <tunnel alias="Database" connectionType="1" hostname="db.internal" port="15432" toPort="5432"/>
  </connection>
  <connection alias="Alias only" allowRemote="false" hostname="my-alias" port="22" username="root">
    <tunnel alias="T" connectionType="0" hostname="localhost" port="9000" toPort="9000"/>
  </connection>
</kstm>
)";

const QByteArray gstmXml = R"(<?xml version="1.0" encoding="UTF-8"?>
<sshtunnel>
  <name>Database</name>
  <host>bastion.example.com</host>
  <port>2200</port>
  <login>bob</login>
  <privkey>/home/bob/.ssh/id_ed25519</privkey>
  <autostart>1</autostart>
  <restart>1</restart>
  <notify>1</notify>
  <maxrestarts>5</maxrestarts>
  <preset>0</preset>
  <tunnel>
    <type>local</type><port1>5432</port1><host>db.internal</host><port2>5432</port2>
  </tunnel>
  <tunnel>
    <type>remote</type><port1>9000</port1><host>localhost</host><port2>3000</port2>
  </tunnel>
  <tunnel>
    <type>dynamic</type><port1>1080</port1><host></host><port2></port2>
  </tunnel>
</sshtunnel>
)";

const QByteArray gstmPresetXml = R"(<?xml version="1.0" encoding="UTF-8"?>
<sshtunnel>
  <name>Preset</name>
  <host>work-alias</host>
  <port>2222</port>
  <login>ignored</login>
  <privkey>/ignored/key</privkey>
  <autostart>0</autostart>
  <restart>0</restart>
  <maxrestarts>9</maxrestarts>
  <preset>1</preset>
  <tunnel>
    <type>dynamic</type><port1>1080</port1><host></host><port2></port2>
  </tunnel>
</sshtunnel>
)";

} // namespace

class TestImporters : public QObject
{
    Q_OBJECT

  private slots:
    void importsKstmConnectionsAndTunnelTypes();
    void kstmAllowRemoteMapsOnlyLocalForwardsToWildcard();
    void rejectsInvalidKstmXml();
    void importsGstmTunnel();
    void importsGstmPresetAsSshConfigAlias();
    void gstmDefaultsWhenOptionalFieldsAreMissing();
    void rejectsInvalidGstmXml();
    void importsGstmDirectoryAndCollectsErrors();
    void importsFileByRootElement();
};

void TestImporters::importsKstmConnectionsAndTunnelTypes()
{
    const ImportResult result = LegacyImporter::fromKstmXml(kstmXml);
    QVERIFY2(result.errors.isEmpty(), qPrintable(result.errors.join(QLatin1Char('\n'))));
    QCOMPARE(result.profiles.size(), 2);

    const Profile& web = result.profiles.at(0);
    QVERIFY(!web.id.isEmpty());
    QCOMPARE(web.name, QStringLiteral("Web"));
    QCOMPARE(web.host, QStringLiteral("example.com"));
    QCOMPARE(web.port, 2222);
    QCOMPARE(web.user, QStringLiteral("alice"));
    QCOMPARE(web.tunnels.size(), 3);

    const Tunnel& http = web.tunnels.at(0);
    QCOMPARE(http.name, QStringLiteral("HTTP"));
    QCOMPARE(http.type, TunnelType::Local);
    QCOMPARE(http.listenPort, 8080);
    QCOMPARE(http.remoteHost, QStringLiteral("localhost"));
    QCOMPARE(http.remotePort, 80);
    QCOMPARE(http.bindAddress, QStringLiteral("0.0.0.0"));

    const Tunnel& socks = web.tunnels.at(1);
    QCOMPARE(socks.type, TunnelType::Dynamic);
    QCOMPARE(socks.listenPort, 1080);
    QCOMPARE(socks.bindAddress, QStringLiteral("127.0.0.1"));

    const Tunnel& db = web.tunnels.at(2);
    QCOMPARE(db.type, TunnelType::Remote);
    QCOMPARE(db.listenPort, 15432);
    QCOMPARE(db.remoteHost, QStringLiteral("db.internal"));
    QCOMPARE(db.remotePort, 5432);

    const Profile& alias = result.profiles.at(1);
    QCOMPARE(alias.name, QStringLiteral("Alias only"));
    QCOMPARE(alias.host, QStringLiteral("my-alias"));
    QCOMPARE(alias.tunnels.first().bindAddress, QStringLiteral("127.0.0.1"));
}

void TestImporters::kstmAllowRemoteMapsOnlyLocalForwardsToWildcard()
{
    const ImportResult result = LegacyImporter::fromKstmXml(kstmXml);
    QCOMPARE(result.profiles.first().tunnels.at(0).bindAddress, QStringLiteral("0.0.0.0"));
    QCOMPARE(result.profiles.first().tunnels.at(1).bindAddress, QStringLiteral("127.0.0.1"));
    QCOMPARE(result.profiles.first().tunnels.at(2).bindAddress, QStringLiteral("127.0.0.1"));
}

void TestImporters::rejectsInvalidKstmXml()
{
    const ImportResult result = LegacyImporter::fromKstmXml("<not-kstm/>");
    QVERIFY(!result.errors.isEmpty());
    QVERIFY(result.profiles.isEmpty());
}

void TestImporters::importsGstmTunnel()
{
    const ImportResult result = LegacyImporter::fromGstmXml(gstmXml);
    QVERIFY2(result.errors.isEmpty(), qPrintable(result.errors.join(QLatin1Char('\n'))));
    QCOMPARE(result.profiles.size(), 1);
    const Profile& p = result.profiles.first();
    QCOMPARE(p.name, QStringLiteral("Database"));
    QCOMPARE(p.host, QStringLiteral("bastion.example.com"));
    QCOMPARE(p.port, 2200);
    QCOMPARE(p.user, QStringLiteral("bob"));
    QCOMPARE(p.identityFile, QStringLiteral("/home/bob/.ssh/id_ed25519"));
    QCOMPARE(p.autoConnect, true);
    QCOMPARE(p.autoRestart, true);
    QCOMPARE(p.maxRestarts, 5);
    QCOMPARE(p.tunnels.size(), 3);
    QCOMPARE(p.tunnels.at(0).type, TunnelType::Local);
    QCOMPARE(p.tunnels.at(0).listenPort, 5432);
    QCOMPARE(p.tunnels.at(0).remoteHost, QStringLiteral("db.internal"));
    QCOMPARE(p.tunnels.at(0).remotePort, 5432);
    QCOMPARE(p.tunnels.at(1).type, TunnelType::Remote);
    QCOMPARE(p.tunnels.at(1).listenPort, 9000);
    QCOMPARE(p.tunnels.at(2).type, TunnelType::Dynamic);
    QCOMPARE(p.tunnels.at(2).listenPort, 1080);
    QCOMPARE(p.tunnels.at(2).bindAddress, QStringLiteral("127.0.0.1"));
}

void TestImporters::importsGstmPresetAsSshConfigAlias()
{
    const ImportResult result = LegacyImporter::fromGstmXml(gstmPresetXml);
    QVERIFY2(result.errors.isEmpty(), qPrintable(result.errors.join(QLatin1Char('\n'))));
    const Profile& p = result.profiles.first();
    QCOMPARE(p.host, QStringLiteral("work-alias"));
    QCOMPARE(p.port, 0);
    QVERIFY(p.user.isEmpty());
    QVERIFY(p.identityFile.isEmpty());
    QCOMPARE(p.autoConnect, false);
    QCOMPARE(p.autoRestart, false);
}

void TestImporters::gstmDefaultsWhenOptionalFieldsAreMissing()
{
    const QByteArray xml = R"(<sshtunnel>
        <name>Minimal</name>
        <host>example.com</host>
    </sshtunnel>)";
    const ImportResult result = LegacyImporter::fromGstmXml(xml);
    QVERIFY(result.errors.isEmpty());
    QCOMPARE(result.profiles.size(), 1);
    const Profile& p = result.profiles.first();
    QCOMPARE(p.port, 22);
    QCOMPARE(p.maxRestarts, 3);
    QCOMPARE(p.autoConnect, false);
    QCOMPARE(p.autoRestart, false);
    QVERIFY(p.tunnels.isEmpty());
}

void TestImporters::rejectsInvalidGstmXml()
{
    const ImportResult result = LegacyImporter::fromGstmXml("<other/>");
    QVERIFY(!result.errors.isEmpty());
    QVERIFY(result.profiles.isEmpty());
}

void TestImporters::importsGstmDirectoryAndCollectsErrors()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile good(dir.filePath(QStringLiteral("a.gstm")));
    QVERIFY(good.open(QIODevice::WriteOnly));
    good.write(gstmXml);
    good.close();

    QFile bad(dir.filePath(QStringLiteral("b.gstm")));
    QVERIFY(bad.open(QIODevice::WriteOnly));
    bad.write("<broken");
    bad.close();

    QFile ignored(dir.filePath(QStringLiteral("notes.txt")));
    QVERIFY(ignored.open(QIODevice::WriteOnly));
    ignored.write(gstmXml);
    ignored.close();

    const ImportResult result = LegacyImporter::fromGstmDirectory(dir.path());
    QCOMPARE(result.profiles.size(), 1);
    QCOMPARE(result.errors.size(), 1);
    QVERIFY(result.errors.first().contains(QStringLiteral("b.gstm")));
}

void TestImporters::importsFileByRootElement()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString kstmPath = dir.filePath(QStringLiteral("legacy.xml"));
    const QString gstmPath = dir.filePath(QStringLiteral("legacy.gstm"));
    {
        QFile f(kstmPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(kstmXml);
    }
    {
        QFile f(gstmPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(gstmXml);
    }

    const ImportResult kstmResult = LegacyImporter::fromFile(kstmPath);
    QVERIFY(kstmResult.errors.isEmpty());
    QCOMPARE(kstmResult.profiles.size(), 2);

    const ImportResult gstmResult = LegacyImporter::fromFile(gstmPath);
    QVERIFY(gstmResult.errors.isEmpty());
    QCOMPARE(gstmResult.profiles.size(), 1);

    const ImportResult missing = LegacyImporter::fromFile(dir.filePath(QStringLiteral("nope.xml")));
    QVERIFY(!missing.errors.isEmpty());
    QVERIFY(missing.profiles.isEmpty());
}

QTEST_GUILESS_MAIN(TestImporters)
#include "test_importers.moc"
