// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "config/profilestore.h"
#include "ssh/process.h"
#include "ssh/profilemanager.h"
#include "ssh/qprocesssshprocess.h"
#include "ssh/scheduler.h"
#include "ui/mainwindow.h"

#include <KAboutData>
#include <KDBusService>
#include <KLocalizedString>

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QLocale>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStringList>

using namespace kstm;

namespace {

void addCliOptions(QCommandLineParser& parser)
{
    parser.addOption(QCommandLineOption(QStringLiteral("connect"),
                                        i18n("Connect a profile by name on startup."),
                                        QStringLiteral("profile")));
    parser.addOption(QCommandLineOption(QStringLiteral("disconnect"),
                                        i18n("Disconnect a profile by name on startup."),
                                        QStringLiteral("profile")));
    parser.addOption(QCommandLineOption(QStringLiteral("minimized"),
                                        i18n("Start minimized in the system tray.")));
}

void applyCommandLine(QCommandLineParser& parser, ui::MainWindow& window)
{
    const bool minimized = parser.isSet(QStringLiteral("minimized"));
    window.applyCliCommand(parser.value(QStringLiteral("connect")),
                           parser.value(QStringLiteral("disconnect")), minimized);
}

} // namespace

int main(int argc, char** argv)
{
    // Keep the interface English even when Qt or KDE has translations for the
    // system locale installed.
    qputenv("LC_ALL", QByteArrayLiteral("C.UTF-8"));
    qputenv("LANGUAGE", QByteArrayLiteral("en"));
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    QApplication app(argc, argv);
    KLocalizedString::setLanguages(QStringList{QStringLiteral("en")});
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("kstm"));

    KAboutData about(QStringLiteral("kstm"), i18n("Modern KSTM"), QStringLiteral(KSTM_VERSION),
                     i18n("KDE SSH tunnel manager"), KAboutLicense::GPL_V3,
                     i18n("Copyright 2026 Modern KSTM contributors"), QString(),
                     QStringLiteral("https://github.com/leandroluiz/modern-kstm"));
    about.setOrganizationDomain(QByteArrayLiteral("io.github.kstm"));
    about.setDesktopFileName(QStringLiteral(KSTM_APP_ID));
    about.addAuthor(i18n("Modern KSTM contributors"), i18n("Developers"));
    about.addCredit(i18n("Adrià Julià i Juanola"), i18n("Original KSTM author"));
    about.addCredit(i18n("Mark Smulders"), i18n("Original gSTM author"));
    about.addCredit(i18n("gSTM contributors"), i18n("Feature inspiration"));
    KAboutData::setApplicationData(about);
    QGuiApplication::setDesktopFileName(QStringLiteral(KSTM_APP_ID));

    QCommandLineParser parser;
    parser.setApplicationDescription(i18n("KDE SSH tunnel manager"));
    parser.addHelpOption();
    parser.addVersionOption();
    addCliOptions(parser);
    parser.process(app);

    KDBusService service(KDBusService::Unique | KDBusService::NoExitOnFailure, &app);

    QtScheduler scheduler;
    ProfileStore store(ProfileStore::defaultFilePath());
    const QString askpassPath = QStandardPaths::findExecutable(QStringLiteral("ksshaskpass"));
    ProfileManager manager(
        store,
        []() -> std::unique_ptr<SshProcess> { return std::make_unique<QProcessSshProcess>(); },
        &scheduler, askpassPath);

    QString loadError;
    const bool loaded = manager.load(&loadError);
    if (!loaded) {
        QMessageBox::warning(nullptr, i18n("Could not load profiles"),
                             i18n("The profiles file could not be loaded:\n%1").arg(loadError));
    }

    ui::MainWindow window(&manager);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &manager, &ProfileManager::shutdown);
    QObject::connect(&service, &KDBusService::activateRequested, &app,
                     [&window](const QStringList& arguments, const QString&) {
                         QStringList args = arguments;
                         if (!args.isEmpty() &&
                             (args.first() == QCoreApplication::applicationFilePath() ||
                              args.first() == QCoreApplication::applicationName())) {
                             args.removeFirst();
                         }
                         if (args.isEmpty()) {
                             window.showAndRaise();
                             return;
                         }
                         QCommandLineParser parser;
                         parser.addHelpOption();
                         parser.addVersionOption();
                         addCliOptions(parser);
                         if (!parser.parse(args)) {
                             window.showAndRaise();
                             return;
                         }
                         applyCommandLine(parser, window);
                     });

    applyCommandLine(parser, window);
    manager.connectAutoProfiles();
    return app.exec();
}
