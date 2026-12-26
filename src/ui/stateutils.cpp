// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/stateutils.h"

#include <KLocalizedString>

#include <QPainter>
#include <QPixmap>

namespace kstm::ui {

QString stateDisplayName(ConnectionState state)
{
    switch (state) {
    case ConnectionState::Disconnected:
        return i18n("Disconnected");
    case ConnectionState::Connecting:
        return i18n("Connecting...");
    case ConnectionState::Connected:
        return i18n("Connected");
    case ConnectionState::Restarting:
        return i18n("Reconnecting...");
    case ConnectionState::Stopping:
        return i18n("Stopping...");
    case ConnectionState::Error:
        return i18n("Error");
    }
    return i18n("Disconnected");
}

QIcon stateIcon(ConnectionState state)
{
    QColor color;
    switch (state) {
    case ConnectionState::Connected:
        color = QColor(QStringLiteral("#2e9b4f"));
        break;
    case ConnectionState::Connecting:
    case ConnectionState::Restarting:
    case ConnectionState::Stopping:
        color = QColor(QStringLiteral("#d99000"));
        break;
    case ConnectionState::Error:
        color = QColor(QStringLiteral("#d64545"));
        break;
    case ConnectionState::Disconnected:
    default:
        color = QColor(QStringLiteral("#8a8a8a"));
        break;
    }

    QPixmap pixmap(16, 16);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawEllipse(3, 3, 10, 10);
    painter.end();
    return QIcon(pixmap);
}

QString tunnelTypeDisplayName(TunnelType type)
{
    switch (type) {
    case TunnelType::Local:
        return i18n("Local (-L)");
    case TunnelType::Remote:
        return i18n("Remote (-R)");
    case TunnelType::Dynamic:
        return i18n("SOCKS (-D)");
    }
    return QString();
}

QIcon appIcon()
{
    return QIcon(QStringLiteral(":/icons/kstm.svg"));
}

} // namespace kstm::ui
