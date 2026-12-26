// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "domain/profile.h"
#include "domain/tunnel.h"
#include "ui/profiledialog.h"
#include "ui/stateutils.h"
#include "ui/tunneldialog.h"

#include <QComboBox>
#include <QFile>
#include <QImage>
#include <QLineEdit>
#include <QSpinBox>
#include <QTest>

using namespace kstm;
using namespace kstm::ui;

namespace {

Profile validProfile()
{
    Profile p;
    p.id = QStringLiteral("p1");
    p.name = QStringLiteral("Server");
    p.host = QStringLiteral("example.com");
    p.user = QStringLiteral("alice");
    Tunnel t;
    t.id = QStringLiteral("t1");
    t.name = QStringLiteral("SOCKS");
    t.type = TunnelType::Dynamic;
    t.bindAddress = QStringLiteral("127.0.0.1");
    t.listenPort = 1080;
    p.tunnels = {t};
    return p;
}

} // namespace

class TestUi : public QObject
{
    Q_OBJECT

  private slots:
    void tunnelDialogRoundTripsTunnel();
    void tunnelDialogValidatesLocalDestination();
    void tunnelDialogAllowsEmptyDestinationForSocks();
    void profileDialogValidatesProfileAndDuplicateName();
    void appIconProvidesVisiblePixmap();
};

void TestUi::tunnelDialogRoundTripsTunnel()
{
    TunnelDialog dialog;
    Tunnel tunnel;
    tunnel.id = QStringLiteral("tunnel-id");
    tunnel.name = QStringLiteral("Database");
    tunnel.type = TunnelType::Remote;
    tunnel.bindAddress = QStringLiteral("127.0.0.1");
    tunnel.listenPort = 15432;
    tunnel.remoteHost = QStringLiteral("db.internal");
    tunnel.remotePort = 5432;
    tunnel.enabled = false;

    dialog.setTunnel(tunnel);
    const Tunnel result = dialog.tunnel();
    QCOMPARE(result.id, tunnel.id);
    QCOMPARE(result.name, tunnel.name);
    QCOMPARE(result.type, tunnel.type);
    QCOMPARE(result.bindAddress, tunnel.bindAddress);
    QCOMPARE(result.listenPort, tunnel.listenPort);
    QCOMPARE(result.remoteHost, tunnel.remoteHost);
    QCOMPARE(result.remotePort, tunnel.remotePort);
    QCOMPARE(result.enabled, tunnel.enabled);
    QVERIFY(dialog.validateCurrent().isValid());
}

void TestUi::tunnelDialogValidatesLocalDestination()
{
    TunnelDialog dialog;
    Tunnel tunnel;
    tunnel.id = QStringLiteral("t1");
    tunnel.name = QStringLiteral("Web");
    tunnel.type = TunnelType::Local;
    tunnel.bindAddress = QStringLiteral("127.0.0.1");
    tunnel.listenPort = 8080;
    tunnel.remoteHost = QStringLiteral("localhost");
    tunnel.remotePort = 80;
    dialog.setTunnel(tunnel);

    auto* remoteHost = dialog.findChild<QLineEdit*>(QStringLiteral("remoteHostEdit"));
    QVERIFY(remoteHost);
    remoteHost->setText(QStringLiteral("-oProxyCommand=bad"));
    const ValidationResult result = dialog.validateCurrent();
    QVERIFY(!result.isValid());
    QVERIFY(result.errors.join(QLatin1Char('\n'))
                .contains(QStringLiteral("destination"), Qt::CaseInsensitive));
}

void TestUi::tunnelDialogAllowsEmptyDestinationForSocks()
{
    TunnelDialog dialog;
    Tunnel tunnel;
    tunnel.id = QStringLiteral("t1");
    tunnel.name = QStringLiteral("SOCKS");
    tunnel.type = TunnelType::Dynamic;
    tunnel.bindAddress = QStringLiteral("127.0.0.1");
    tunnel.listenPort = 1080;
    tunnel.remoteHost.clear();
    tunnel.remotePort = 0;
    dialog.setTunnel(tunnel);

    auto* typeCombo = dialog.findChild<QComboBox*>(QStringLiteral("typeCombo"));
    auto* remoteHost = dialog.findChild<QLineEdit*>(QStringLiteral("remoteHostEdit"));
    QVERIFY(typeCombo);
    QVERIFY(remoteHost);
    QVERIFY(!remoteHost->isEnabled());
    QVERIFY(dialog.validateCurrent().isValid());
    const Tunnel result = dialog.tunnel();
    QCOMPARE(result.type, TunnelType::Dynamic);
    QVERIFY(result.remoteHost.isEmpty());
    QCOMPARE(result.remotePort, 0);
}

void TestUi::profileDialogValidatesProfileAndDuplicateName()
{
    ProfileDialog dialog({QStringLiteral("Existing")});
    dialog.setProfile(validProfile());
    QVERIFY2(dialog.validateCurrent().isValid(),
             qPrintable(dialog.validateCurrent().errors.join(QLatin1Char('\n'))));

    auto* nameEdit = dialog.findChild<QLineEdit*>(QStringLiteral("nameEdit"));
    QVERIFY(nameEdit);
    nameEdit->setText(QStringLiteral("Existing"));
    ValidationResult duplicate = dialog.validateCurrent();
    QVERIFY(!duplicate.isValid());
    QVERIFY(duplicate.errors.join(QLatin1Char('\n')).contains(QStringLiteral("already exists")));

    nameEdit->setText(QStringLiteral("New name"));
    auto* hostEdit = dialog.findChild<QLineEdit*>(QStringLiteral("hostEdit"));
    QVERIFY(hostEdit);
    hostEdit->setText(QStringLiteral("bad host"));
    ValidationResult invalidHost = dialog.validateCurrent();
    QVERIFY(!invalidHost.isValid());
    QVERIFY(invalidHost.errors.join(QLatin1Char('\n')).contains(QStringLiteral("Host")));

    hostEdit->setText(QStringLiteral("example.com"));
    const Profile result = dialog.profile();
    QCOMPARE(result.name, QStringLiteral("New name"));
    QCOMPARE(result.tunnels.size(), 1);
    QCOMPARE(result.tunnels.first().type, TunnelType::Dynamic);
}

void TestUi::appIconProvidesVisiblePixmap()
{
    QVERIFY2(QFile::exists(QStringLiteral(":/icons/kstm.svg")),
             "Embedded application icon resource is missing");

    const QIcon icon = appIcon();
    QVERIFY(!icon.isNull());
    const QImage image = icon.pixmap(32, 32).toImage();
    QVERIFY(!image.isNull());

    bool hasColoredOpaquePixel = false;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor color = image.pixelColor(x, y);
            if (color.alpha() > 0 && color.saturation() > 0) {
                hasColoredOpaquePixel = true;
                break;
            }
        }
        if (hasColoredOpaquePixel) {
            break;
        }
    }
    QVERIFY2(hasColoredOpaquePixel, "Application icon rendered blank or white");
}

QTEST_MAIN(TestUi)
#include "test_ui.moc"
