// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "config/profilestore.h"
#include "ssh/profilemanager.h"
#include "testhelpers.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace kstm;
using namespace kstm::test;

namespace {

Profile makeProfile(const QString& id, const QString& name, bool autoConnect = false)
{
    Profile p;
    p.id = id;
    p.name = name;
    p.host = QStringLiteral("example.com");
    p.askpass = false;
    p.autoConnect = autoConnect;
    Tunnel t;
    t.id = QStringLiteral("t-") + id;
    t.name = QStringLiteral("SOCKS");
    t.type = TunnelType::Dynamic;
    t.bindAddress = QStringLiteral("127.0.0.1");
    t.listenPort = 1080;
    p.tunnels = {t};
    return p;
}

struct ManagerFixture
{
    QTemporaryDir dir;
    QList<FakeProcess*> processes;
    FakeScheduler scheduler;

    ProfileStore store() const
    {
        return ProfileStore(dir.filePath(QStringLiteral("profiles.json")));
    }

    ProfileManager::ProcessFactory factory = [this]() -> std::unique_ptr<SshProcess> {
        auto process = std::make_unique<FakeProcess>();
        processes.append(process.get());
        return process;
    };
};

} // namespace

class TestProfileManager : public QObject
{
    Q_OBJECT

  private slots:
    void addsUpdatesAndRemovesProfilesPersistently();
    void rejectsInvalidProfileAndDuplicateName();
    void connectsUsingStoredProfileAndAskpassPath();
    void blocksEditingActiveProfile();
    void connectsAutoProfilesOnRequest();
    void importsProfilesWithUniqueNames();
    void loadReportsCorruptStore();
    void shutdownDisconnectsRunningProfiles();
};

void TestProfileManager::addsUpdatesAndRemovesProfilesPersistently()
{
    ManagerFixture f;
    QVERIFY(f.dir.isValid());
    ProfileManager manager(f.store(), f.factory, &f.scheduler, QString());
    QVERIFY(manager.load());

    QString error;
    Profile p = makeProfile(QStringLiteral("p1"), QStringLiteral("One"));
    QVERIFY2(manager.addProfile(p, &error), qPrintable(error));
    QCOMPARE(manager.profiles().size(), 1);

    p.name = QStringLiteral("Renamed");
    p.port = 2222;
    QVERIFY2(manager.updateProfile(p, &error), qPrintable(error));
    QCOMPARE(manager.profiles().first().name, QStringLiteral("Renamed"));
    QCOMPARE(manager.profiles().first().port, 2222);

    // A second manager loading the same file sees the update.
    ProfileManager reloaded(f.store(), f.factory, &f.scheduler, QString());
    QVERIFY(reloaded.load());
    QCOMPARE(reloaded.profiles().size(), 1);
    QCOMPARE(reloaded.profiles().first().name, QStringLiteral("Renamed"));

    QVERIFY2(manager.removeProfile(QStringLiteral("p1"), &error), qPrintable(error));
    QVERIFY(manager.profiles().isEmpty());

    ProfileManager afterRemove(f.store(), f.factory, &f.scheduler, QString());
    QVERIFY(afterRemove.load());
    QVERIFY(afterRemove.profiles().isEmpty());
}

void TestProfileManager::rejectsInvalidProfileAndDuplicateName()
{
    ManagerFixture f;
    ProfileManager manager(f.store(), f.factory, &f.scheduler, QString());
    QVERIFY(manager.load());

    QString error;
    Profile invalid = makeProfile(QStringLiteral("bad"), QStringLiteral("Bad"));
    invalid.host.clear();
    QVERIFY(!manager.addProfile(invalid, &error));
    QVERIFY(error.contains(QStringLiteral("Host")));
    QVERIFY(manager.profiles().isEmpty());

    QVERIFY(manager.addProfile(makeProfile(QStringLiteral("p1"), QStringLiteral("Same")), &error));
    QVERIFY(!manager.addProfile(makeProfile(QStringLiteral("p2"), QStringLiteral("Same")), &error));
    QVERIFY(error.contains(QStringLiteral("already exists")));
    QCOMPARE(manager.profiles().size(), 1);
}

void TestProfileManager::connectsUsingStoredProfileAndAskpassPath()
{
    ManagerFixture f;
    ProfileManager manager(f.store(), f.factory, &f.scheduler,
                           QStringLiteral("/usr/bin/ksshaskpass"));
    QVERIFY(manager.load());

    Profile p = makeProfile(QStringLiteral("p1"), QStringLiteral("One"));
    p.askpass = true;
    QString error;
    QVERIFY2(manager.addProfile(p, &error), qPrintable(error));
    QVERIFY2(manager.connectProfile(QStringLiteral("p1"), &error), qPrintable(error));

    QCOMPARE(manager.state(QStringLiteral("p1")), ConnectionState::Connecting);
    QCOMPARE(f.processes.size(), 1);
    QCOMPARE(f.processes.first()->lastCommand.environment.value(QStringLiteral("SSH_ASKPASS")),
             QStringLiteral("/usr/bin/ksshaskpass"));
    QVERIFY2(manager.connectProfile(QStringLiteral("p1"), &error) == false,
             "Connecting an already active profile must fail");

    f.processes.first()->emitStarted();
    QCOMPARE(manager.state(QStringLiteral("p1")), ConnectionState::Connected);
    manager.disconnectProfile(QStringLiteral("p1"));
    QCOMPARE(manager.state(QStringLiteral("p1")), ConnectionState::Stopping);
    f.processes.first()->emitFinished(0);
    QCOMPARE(manager.state(QStringLiteral("p1")), ConnectionState::Disconnected);
}

void TestProfileManager::blocksEditingActiveProfile()
{
    ManagerFixture f;
    ProfileManager manager(f.store(), f.factory, &f.scheduler, QString());
    QVERIFY(manager.load());
    QString error;
    Profile p = makeProfile(QStringLiteral("p1"), QStringLiteral("One"));
    QVERIFY(manager.addProfile(p, &error));
    QVERIFY(manager.connectProfile(QStringLiteral("p1"), &error));
    f.processes.first()->emitStarted();

    p.name = QStringLiteral("Changed");
    QVERIFY(!manager.updateProfile(p, &error));
    QVERIFY(error.contains(QStringLiteral("disconnect"), Qt::CaseInsensitive));
    QVERIFY(!manager.removeProfile(QStringLiteral("p1"), &error));
    QCOMPARE(manager.profiles().first().name, QStringLiteral("One"));
}

void TestProfileManager::connectsAutoProfilesOnRequest()
{
    ManagerFixture f;
    ProfileManager manager(f.store(), f.factory, &f.scheduler, QString());
    QVERIFY(manager.load());
    QString error;
    QVERIFY(manager.addProfile(makeProfile(QStringLiteral("auto"), QStringLiteral("Auto"), true),
                               &error));
    QVERIFY(manager.addProfile(makeProfile(QStringLiteral("manual"), QStringLiteral("Manual")),
                               &error));

    manager.connectAutoProfiles();
    QCOMPARE(f.processes.size(), 1);
    QCOMPARE(manager.state(QStringLiteral("auto")), ConnectionState::Connecting);
    QCOMPARE(manager.state(QStringLiteral("manual")), ConnectionState::Disconnected);
}

void TestProfileManager::importsProfilesWithUniqueNames()
{
    ManagerFixture f;
    ProfileManager manager(f.store(), f.factory, &f.scheduler, QString());
    QVERIFY(manager.load());
    QString error;
    QVERIFY(manager.addProfile(makeProfile(QStringLiteral("p1"), QStringLiteral("Same")), &error));

    Profile imported = makeProfile(QStringLiteral("imp"), QStringLiteral("Same"));
    QVERIFY2(manager.importProfiles({imported}, &error), qPrintable(error));
    QCOMPARE(manager.profiles().size(), 2);
    QCOMPARE(manager.profiles().at(1).name, QStringLiteral("Same (2)"));
    QVERIFY(manager.profiles().at(1).id != imported.id);
}

void TestProfileManager::loadReportsCorruptStore()
{
    ManagerFixture f;
    QFile file(f.dir.filePath(QStringLiteral("profiles.json")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{broken");
    file.close();

    ProfileManager manager(f.store(), f.factory, &f.scheduler, QString());
    QString error;
    QVERIFY(!manager.load(&error));
    QVERIFY(!error.isEmpty());
}

void TestProfileManager::shutdownDisconnectsRunningProfiles()
{
    ManagerFixture f;
    ProfileManager manager(f.store(), f.factory, &f.scheduler, QString());
    QVERIFY(manager.load());
    QString error;
    QVERIFY(manager.addProfile(makeProfile(QStringLiteral("p1"), QStringLiteral("One")), &error));
    QVERIFY(manager.connectProfile(QStringLiteral("p1"), &error));
    f.processes.first()->emitStarted();

    manager.shutdown();
    QVERIFY(f.processes.first()->terminateCount + f.processes.first()->killCount >= 1);
}

QTEST_GUILESS_MAIN(TestProfileManager)
#include "test_profilemanager.moc"
