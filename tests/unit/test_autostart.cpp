// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/autostart.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace kstm;

class TestAutostart : public QObject
{
    Q_OBJECT

  private slots:
    void defaultPathUsesAutostartDirectory();
    void enablesAndDisablesAutostartFile();
    void disablingMissingFileSucceeds();
};

void TestAutostart::defaultPathUsesAutostartDirectory()
{
    const QString path = AutostartManager::defaultFilePath();
    QVERIFY(path.contains(QStringLiteral("/autostart/")));
    QVERIFY(path.endsWith(QStringLiteral(".desktop")));
}

void TestAutostart::enablesAndDisablesAutostartFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("autostart/kstm.desktop"));
    AutostartManager manager(path);
    QVERIFY(!manager.isEnabled());

    QString error;
    QVERIFY2(manager.setEnabled(true, &error), qPrintable(error));
    QVERIFY(manager.isEnabled());

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString content = QString::fromUtf8(file.readAll());
    QVERIFY(content.contains(QStringLiteral("[Desktop Entry]")));
    QVERIFY(content.contains(QStringLiteral("--minimized")));
    QVERIFY(content.contains(QStringLiteral("Type=Application")));
    QVERIFY(content.contains(QStringLiteral("Name=Modern KSTM")));

    QVERIFY2(manager.setEnabled(false, &error), qPrintable(error));
    QVERIFY(!manager.isEnabled());
    QVERIFY(!QFile::exists(path));
}

void TestAutostart::disablingMissingFileSucceeds()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    AutostartManager manager(dir.filePath(QStringLiteral("missing.desktop")));
    QString error;
    QVERIFY2(manager.setEnabled(false, &error), qPrintable(error));
}

QTEST_GUILESS_MAIN(TestAutostart)
#include "test_autostart.moc"
