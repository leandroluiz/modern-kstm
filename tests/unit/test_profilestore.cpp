// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "config/profilestore.h"
#include "domain/profile.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

using namespace kstm;

namespace {

Profile sampleProfile()
{
    Profile p;
    p.id = QStringLiteral("profile-1");
    p.name = QStringLiteral("Production");
    p.host = QStringLiteral("bastion.example.com");
    p.port = 2222;
    p.user = QStringLiteral("alice");
    p.identityFile = QStringLiteral("/home/alice/.ssh/id_ed25519");
    p.askpass = false;
    p.acceptNewHostKeys = true;
    p.autoConnect = true;
    p.autoRestart = true;
    p.maxRestarts = 7;

    Tunnel local;
    local.id = QStringLiteral("tunnel-1");
    local.name = QStringLiteral("HTTP");
    local.type = TunnelType::Local;
    local.bindAddress = QStringLiteral("127.0.0.1");
    local.listenPort = 8080;
    local.remoteHost = QStringLiteral("web.internal");
    local.remotePort = 80;
    local.enabled = true;

    Tunnel remote;
    remote.id = QStringLiteral("tunnel-2");
    remote.name = QStringLiteral("DB");
    remote.type = TunnelType::Remote;
    remote.bindAddress = QStringLiteral("0.0.0.0");
    remote.listenPort = 15432;
    remote.remoteHost = QStringLiteral("db.internal");
    remote.remotePort = 5432;
    remote.enabled = false;

    Tunnel dynamic;
    dynamic.id = QStringLiteral("tunnel-3");
    dynamic.name = QStringLiteral("SOCKS");
    dynamic.type = TunnelType::Dynamic;
    dynamic.bindAddress = QStringLiteral("::1");
    dynamic.listenPort = 1080;
    dynamic.remoteHost.clear();
    dynamic.remotePort = 0;
    dynamic.enabled = true;

    p.tunnels = {local, remote, dynamic};
    return p;
}

bool hasGroupOrOtherPermissions(const QFileDevice::Permissions& permissions)
{
    const auto forbidden = QFileDevice::ReadGroup | QFileDevice::WriteGroup |
                           QFileDevice::ExeGroup | QFileDevice::ReadOther |
                           QFileDevice::WriteOther | QFileDevice::ExeOther;
    return (permissions & forbidden) != 0;
}

} // namespace

class TestProfileStore : public QObject
{
    Q_OBJECT

  private slots:
    void roundTripsAllFields();
    void savesAtomicallyWithPrivatePermissions();
    void missingFileIsEmptyAndNotAnError();
    void malformedJsonIsReported();
    void unsupportedVersionIsRejected();
    void invalidTunnelTypeIsRejected();
    void fillsDefaultsForMissingOptionalFields();
    void overwritesExistingFile();
    void serializedFormatIsVersionedJson();
    void defaultPathIsUnderXdgConfig();
};

void TestProfileStore::roundTripsAllFields()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    ProfileStore store(dir.filePath(QStringLiteral("profiles.json")));

    const QList<Profile> input = {sampleProfile()};
    QString error;
    QVERIFY2(store.save(input, &error), qPrintable(error));

    const LoadResult result = store.load();
    QVERIFY2(result.isOk(), qPrintable(result.error));
    QCOMPARE(result.profiles.size(), 1);
    const Profile& p = result.profiles.first();
    QCOMPARE(p.id, QStringLiteral("profile-1"));
    QCOMPARE(p.name, QStringLiteral("Production"));
    QCOMPARE(p.host, QStringLiteral("bastion.example.com"));
    QCOMPARE(p.port, 2222);
    QCOMPARE(p.user, QStringLiteral("alice"));
    QCOMPARE(p.identityFile, QStringLiteral("/home/alice/.ssh/id_ed25519"));
    QCOMPARE(p.askpass, false);
    QCOMPARE(p.acceptNewHostKeys, true);
    QCOMPARE(p.autoConnect, true);
    QCOMPARE(p.autoRestart, true);
    QCOMPARE(p.maxRestarts, 7);
    QCOMPARE(p.tunnels.size(), 3);

    QCOMPARE(p.tunnels.at(0).type, TunnelType::Local);
    QCOMPARE(p.tunnels.at(0).listenPort, 8080);
    QCOMPARE(p.tunnels.at(0).remoteHost, QStringLiteral("web.internal"));
    QCOMPARE(p.tunnels.at(0).remotePort, 80);
    QCOMPARE(p.tunnels.at(1).type, TunnelType::Remote);
    QCOMPARE(p.tunnels.at(1).bindAddress, QStringLiteral("0.0.0.0"));
    QCOMPARE(p.tunnels.at(1).enabled, false);
    QCOMPARE(p.tunnels.at(2).type, TunnelType::Dynamic);
    QCOMPARE(p.tunnels.at(2).bindAddress, QStringLiteral("::1"));
}

void TestProfileStore::savesAtomicallyWithPrivatePermissions()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("profiles.json"));
    ProfileStore store(path);

    QString error;
    QVERIFY2(store.save({sampleProfile()}, &error), qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QVERIFY2(!hasGroupOrOtherPermissions(file.permissions()),
             "profiles.json must not be readable by group or others");
    file.close();

    const QStringList entries = QDir(dir.path()).entryList(QDir::Files);
    QCOMPARE(entries, QStringList{QStringLiteral("profiles.json")});
}

void TestProfileStore::missingFileIsEmptyAndNotAnError()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    ProfileStore store(dir.filePath(QStringLiteral("does-not-exist.json")));
    const LoadResult result = store.load();
    QVERIFY(result.isOk());
    QVERIFY(result.profiles.isEmpty());
}

void TestProfileStore::malformedJsonIsReported()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("profiles.json"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArrayLiteral("{ not json"));
    file.close();

    const LoadResult result = ProfileStore(path).load();
    QVERIFY(!result.isOk());
    QVERIFY(!result.error.isEmpty());
    QVERIFY(result.profiles.isEmpty());
}

void TestProfileStore::unsupportedVersionIsRejected()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("profiles.json"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(QJsonObject{{QStringLiteral("version"), 99},
                                         {QStringLiteral("profiles"), QJsonArray{}}})
                   .toJson());
    file.close();

    const LoadResult result = ProfileStore(path).load();
    QVERIFY(!result.isOk());
    QVERIFY(result.error.contains(QStringLiteral("version"), Qt::CaseInsensitive));
}

void TestProfileStore::invalidTunnelTypeIsRejected()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("profiles.json"));
    const QByteArray json = R"({
        "version": 1,
        "profiles": [{
            "id": "p1",
            "name": "P",
            "host": "h",
            "tunnels": [{"id": "t1", "name": "T", "type": "carrier-pigeon"}]
        }]
    })";
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(json);
    file.close();

    const LoadResult result = ProfileStore(path).load();
    QVERIFY(!result.isOk());
    QVERIFY(result.error.contains(QStringLiteral("carrier-pigeon")));
}

void TestProfileStore::fillsDefaultsForMissingOptionalFields()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("profiles.json"));
    const QByteArray json = R"({
        "version": 1,
        "profiles": [{
            "name": "Minimal",
            "host": "example.com"
        }]
    })";
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(json);
    file.close();

    const LoadResult result = ProfileStore(path).load();
    QVERIFY2(result.isOk(), qPrintable(result.error));
    QCOMPARE(result.profiles.size(), 1);
    const Profile& p = result.profiles.first();
    QVERIFY(!p.id.isEmpty());
    QCOMPARE(p.name, QStringLiteral("Minimal"));
    QCOMPARE(p.host, QStringLiteral("example.com"));
    QCOMPARE(p.port, 0);
    QCOMPARE(p.askpass, true);
    QCOMPARE(p.acceptNewHostKeys, false);
    QCOMPARE(p.autoConnect, false);
    QCOMPARE(p.autoRestart, false);
    QCOMPARE(p.maxRestarts, 3);
    QVERIFY(p.tunnels.isEmpty());
}

void TestProfileStore::overwritesExistingFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    ProfileStore store(dir.filePath(QStringLiteral("profiles.json")));

    QString error;
    QVERIFY2(store.save({sampleProfile()}, &error), qPrintable(error));
    Profile second;
    second.id = QStringLiteral("only");
    second.name = QStringLiteral("Only");
    second.host = QStringLiteral("host");
    QVERIFY2(store.save({second}, &error), qPrintable(error));

    const LoadResult result = store.load();
    QVERIFY(result.isOk());
    QCOMPARE(result.profiles.size(), 1);
    QCOMPARE(result.profiles.first().name, QStringLiteral("Only"));
}

void TestProfileStore::serializedFormatIsVersionedJson()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    ProfileStore store(dir.filePath(QStringLiteral("profiles.json")));
    QString error;
    QVERIFY2(store.save({sampleProfile()}, &error), qPrintable(error));

    QFile file(store.filePath());
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    QVERIFY(doc.isObject());
    QCOMPARE(doc.object().value(QStringLiteral("version")).toInt(), 1);
    const QJsonArray profiles = doc.object().value(QStringLiteral("profiles")).toArray();
    QCOMPARE(profiles.size(), 1);
    const QJsonArray tunnels = profiles.at(0).toObject().value(QStringLiteral("tunnels")).toArray();
    QCOMPARE(tunnels.at(0).toObject().value(QStringLiteral("type")).toString(),
             QStringLiteral("local"));
    QCOMPARE(tunnels.at(1).toObject().value(QStringLiteral("type")).toString(),
             QStringLiteral("remote"));
    QCOMPARE(tunnels.at(2).toObject().value(QStringLiteral("type")).toString(),
             QStringLiteral("dynamic"));
}

void TestProfileStore::defaultPathIsUnderXdgConfig()
{
    const QString path = ProfileStore::defaultFilePath();
    QVERIFY(path.endsWith(QStringLiteral("/kstm-modern/profiles.json")));
}

QTEST_GUILESS_MAIN(TestProfileStore)
#include "test_profilestore.moc"
