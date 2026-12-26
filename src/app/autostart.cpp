// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/autostart.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace kstm {

namespace {

QString escapeExecArgument(QString value)
{
    value.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    value.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    value.replace(QLatin1Char('`'), QStringLiteral("\\`"));
    value.replace(QLatin1Char('$'), QStringLiteral("\\$"));
    return QLatin1Char('"') + value + QLatin1Char('"');
}

} // namespace

AutostartManager::AutostartManager(QString filePath) : m_filePath(std::move(filePath)) {}

QString AutostartManager::defaultFilePath()
{
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (configDir.isEmpty()) {
        configDir = QDir::homePath() + QStringLiteral("/.config");
    }
    return QDir(configDir).filePath(QStringLiteral("autostart/") + QStringLiteral(KSTM_APP_ID) +
                                    QStringLiteral(".desktop"));
}

bool AutostartManager::isEnabled() const
{
    return QFileInfo::exists(m_filePath);
}

bool AutostartManager::setEnabled(bool enabled, QString* error) const
{
    if (!enabled) {
        if (!QFileInfo::exists(m_filePath)) {
            return true;
        }
        if (!QFile::remove(m_filePath)) {
            if (error) {
                *error = QStringLiteral("Could not remove %1").arg(m_filePath);
            }
            return false;
        }
        return true;
    }

    const QFileInfo info(m_filePath);
    if (!QDir().mkpath(info.absolutePath())) {
        if (error) {
            *error = QStringLiteral("Could not create directory %1").arg(info.absolutePath());
        }
        return false;
    }

    const QString executable = QCoreApplication::applicationFilePath();
    const QString content = QStringLiteral("[Desktop Entry]\n"
                                           "Type=Application\n"
                                           "Name=Modern KSTM\n"
                                           "Comment=Manage SSH tunnels\n"
                                           "Exec=%1 --minimized\n"
                                           "Icon=%2\n"
                                           "Terminal=false\n"
                                           "X-GNOME-Autostart-enabled=true\n")
                                .arg(escapeExecArgument(executable), QStringLiteral(KSTM_APP_ID));

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) {
            *error = QStringLiteral("Could not write %1: %2").arg(m_filePath, file.errorString());
        }
        return false;
    }
    file.write(content.toUtf8());
    if (!file.commit()) {
        if (error) {
            *error = QStringLiteral("Could not write %1: %2").arg(m_filePath, file.errorString());
        }
        return false;
    }
    return true;
}

} // namespace kstm
