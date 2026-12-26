// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/stateutils.h"

#include <KLocalizedString>

#include <QPainter>
#include <QPixmap>

// The icon is compiled into the static kstm-ui library. Without an explicit
// reference to the resource initializer the linker drops qrc_resources.cpp and
// the application icon, including the tray icon, resolves to nothing.
static void initKstmResources()
{
    static const bool initialized = [] {
        Q_INIT_RESOURCE(resources);
        return true;
    }();
    Q_UNUSED(initialized);
}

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
    initKstmResources();
    QIcon icon(QStringLiteral(":/icons/kstm.svg"));
    if (icon.isNull() || icon.pixmap(32, 32).isNull()) {
        icon = QIcon::fromTheme(QStringLiteral(KSTM_APP_ID));
    }
    return icon;
}

} // namespace kstm::ui
