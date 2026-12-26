// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "config/legacyimporter.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUuid>
#include <QXmlStreamReader>

namespace kstm {

namespace {

QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString readRootElement(QXmlStreamReader& xml)
{
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            return xml.name().toString();
        }
    }
    return {};
}

QString errorString(const QXmlStreamReader& xml)
{
    return QStringLiteral("XML error at line %1, column %2: %3")
        .arg(xml.lineNumber())
        .arg(xml.columnNumber())
        .arg(xml.errorString());
}

int parseRestartLimit(const QString& text, int fallback)
{
    bool ok = false;
    const int value = text.trimmed().toInt(&ok);
    if (!ok || value < 0) {
        return fallback;
    }
    return value;
}

int parsePortOr(const QString& text, int fallback)
{
    bool ok = false;
    const int value = text.trimmed().toInt(&ok);
    if (!ok || value < 0 || value > 65535) {
        return fallback;
    }
    return value;
}

} // namespace

ImportResult LegacyImporter::fromKstmXml(const QByteArray& data)
{
    ImportResult result;
    QXmlStreamReader xml(data);

    if (!xml.readNextStartElement() || xml.name() != QStringLiteral("kstm")) {
        if (xml.hasError()) {
            result.errors.append(errorString(xml));
        } else {
            result.errors.append(QStringLiteral("Not a KSTM configuration file (missing <kstm>)."));
        }
        return result;
    }

    int connectionIndex = 0;
    while (xml.readNextStartElement()) {
        if (xml.name() != QStringLiteral("connection")) {
            xml.skipCurrentElement();
            continue;
        }
        ++connectionIndex;
        const auto attributes = xml.attributes();

        Profile profile;
        profile.id = newId();
        profile.name = attributes.value(QStringLiteral("alias")).toString().trimmed();
        if (profile.name.isEmpty()) {
            profile.name = QStringLiteral("KSTM connection %1").arg(connectionIndex);
        }
        profile.host = attributes.value(QStringLiteral("hostname")).toString().trimmed();
        profile.port = parsePortOr(attributes.value(QStringLiteral("port")).toString(), 0);
        profile.user = attributes.value(QStringLiteral("username")).toString().trimmed();
        const bool allowRemote =
            attributes.value(QStringLiteral("allowRemote")).toString() == QStringLiteral("true");

        int tunnelIndex = 0;
        while (xml.readNextStartElement()) {
            if (xml.name() != QStringLiteral("tunnel")) {
                xml.skipCurrentElement();
                continue;
            }
            ++tunnelIndex;
            const auto tunnelAttributes = xml.attributes();
            Tunnel tunnel;
            tunnel.id = newId();
            tunnel.name = tunnelAttributes.value(QStringLiteral("alias")).toString().trimmed();
            if (tunnel.name.isEmpty()) {
                tunnel.name = QStringLiteral("Tunnel %1").arg(tunnelIndex);
            }

            bool typeOk = false;
            const int typeValue =
                tunnelAttributes.value(QStringLiteral("connectionType")).toString().toInt(&typeOk);
            switch (typeValue) {
            case 1:
                tunnel.type = TunnelType::Remote;
                break;
            case 2:
                tunnel.type = TunnelType::Dynamic;
                break;
            case 0:
            default:
                tunnel.type = TunnelType::Local;
                break;
            }
            if (!typeOk) {
                tunnel.type = TunnelType::Local;
            }

            tunnel.bindAddress = QStringLiteral("127.0.0.1");
            if (allowRemote && tunnel.type == TunnelType::Local) {
                tunnel.bindAddress = QStringLiteral("0.0.0.0");
            }
            tunnel.listenPort =
                parsePortOr(tunnelAttributes.value(QStringLiteral("port")).toString(), 8080);
            tunnel.remoteHost =
                tunnelAttributes.value(QStringLiteral("hostname")).toString().trimmed();
            tunnel.remotePort =
                parsePortOr(tunnelAttributes.value(QStringLiteral("toPort")).toString(), 80);
            profile.tunnels.append(tunnel);
            xml.skipCurrentElement();
        }
        result.profiles.append(profile);
    }

    if (xml.hasError()) {
        result.errors.append(errorString(xml));
        result.profiles.clear();
    }
    return result;
}

ImportResult LegacyImporter::fromGstmXml(const QByteArray& data)
{
    ImportResult result;
    QXmlStreamReader xml(data);

    if (!xml.readNextStartElement() || xml.name() != QStringLiteral("sshtunnel")) {
        if (xml.hasError()) {
            result.errors.append(errorString(xml));
        } else {
            result.errors.append(
                QStringLiteral("Not a gSTM configuration file (missing <sshtunnel>)."));
        }
        return result;
    }

    Profile profile;
    profile.id = newId();
    profile.port = 22;
    profile.askpass = true;
    profile.maxRestarts = 3;

    QString host;
    QString portText;
    QString login;
    QString privkey;
    QString maxRestartsText;
    bool preset = false;

    while (xml.readNextStartElement()) {
        const QString name = xml.name().toString();
        if (name == QStringLiteral("name")) {
            profile.name = xml.readElementText().trimmed();
        } else if (name == QStringLiteral("host")) {
            host = xml.readElementText().trimmed();
        } else if (name == QStringLiteral("port")) {
            portText = xml.readElementText().trimmed();
        } else if (name == QStringLiteral("login")) {
            login = xml.readElementText().trimmed();
        } else if (name == QStringLiteral("privkey")) {
            privkey = xml.readElementText().trimmed();
        } else if (name == QStringLiteral("autostart")) {
            profile.autoConnect = xml.readElementText().trimmed() == QStringLiteral("1");
        } else if (name == QStringLiteral("restart")) {
            profile.autoRestart = xml.readElementText().trimmed() == QStringLiteral("1");
        } else if (name == QStringLiteral("maxrestarts")) {
            maxRestartsText = xml.readElementText().trimmed();
        } else if (name == QStringLiteral("preset")) {
            preset = xml.readElementText().trimmed() == QStringLiteral("1");
        } else if (name == QStringLiteral("tunnel")) {
            Tunnel tunnel;
            tunnel.id = newId();
            tunnel.bindAddress = QStringLiteral("127.0.0.1");
            tunnel.remoteHost.clear();
            tunnel.remotePort = 0;
            while (xml.readNextStartElement()) {
                const QString field = xml.name().toString();
                if (field == QStringLiteral("type")) {
                    const QString typeText = xml.readElementText().trimmed();
                    if (typeText == QStringLiteral("remote")) {
                        tunnel.type = TunnelType::Remote;
                    } else if (typeText == QStringLiteral("dynamic")) {
                        tunnel.type = TunnelType::Dynamic;
                    } else {
                        tunnel.type = TunnelType::Local;
                    }
                } else if (field == QStringLiteral("port1")) {
                    tunnel.listenPort = parsePortOr(xml.readElementText(), 8080);
                } else if (field == QStringLiteral("host")) {
                    tunnel.remoteHost = xml.readElementText().trimmed();
                } else if (field == QStringLiteral("port2")) {
                    tunnel.remotePort = parsePortOr(xml.readElementText(), 80);
                } else {
                    xml.skipCurrentElement();
                }
            }
            if (tunnel.name.isEmpty()) {
                const bool needsHost = tunnel.type == TunnelType::Remote;
                const QString typeName =
                    tunnel.type == TunnelType::Local
                        ? QStringLiteral("Local")
                        : (needsHost ? QStringLiteral("Remote") : QStringLiteral("SOCKS"));
                tunnel.name = QStringLiteral("%1 %2").arg(typeName).arg(profile.tunnels.size() + 1);
            }
            profile.tunnels.append(tunnel);
        } else {
            xml.skipCurrentElement();
        }
    }

    if (xml.hasError()) {
        result.errors.append(errorString(xml));
        return result;
    }

    profile.host = host;
    if (profile.name.isEmpty()) {
        profile.name = host.isEmpty() ? QStringLiteral("gSTM tunnel") : host;
    }
    if (preset) {
        profile.port = 0;
        profile.user.clear();
        profile.identityFile.clear();
    } else {
        profile.port = portText.isEmpty() ? 22 : parsePortOr(portText, 22);
        profile.user = login;
        profile.identityFile = privkey;
    }
    profile.maxRestarts = maxRestartsText.isEmpty() ? 3 : parseRestartLimit(maxRestartsText, 3);

    // gSTM does not name individual tunnels; ensure each one has a useful display name.
    int generatedIndex = 1;
    for (Tunnel& tunnel : profile.tunnels) {
        if (tunnel.name.isEmpty()) {
            tunnel.name = QStringLiteral("Tunnel %1").arg(generatedIndex);
        }
        ++generatedIndex;
    }

    result.profiles.append(profile);
    return result;
}

ImportResult LegacyImporter::fromFile(const QString& path)
{
    ImportResult result;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        result.errors.append(QStringLiteral("Could not read %1: %2").arg(path, file.errorString()));
        return result;
    }
    const QByteArray data = file.readAll();
    file.close();

    QXmlStreamReader xml(data);
    const QString root = readRootElement(xml);
    if (xml.hasError()) {
        result.errors.append(
            QStringLiteral("%1: %2").arg(QFileInfo(path).fileName(), errorString(xml)));
        return result;
    }
    if (root == QStringLiteral("kstm")) {
        ImportResult parsed = fromKstmXml(data);
        if (!parsed.errors.isEmpty()) {
            result.errors.append(QStringLiteral("%1: %2").arg(
                QFileInfo(path).fileName(), parsed.errors.join(QStringLiteral("; "))));
        }
        result.profiles = parsed.profiles;
        return result;
    }
    if (root == QStringLiteral("sshtunnel")) {
        ImportResult parsed = fromGstmXml(data);
        if (!parsed.errors.isEmpty()) {
            result.errors.append(QStringLiteral("%1: %2").arg(
                QFileInfo(path).fileName(), parsed.errors.join(QStringLiteral("; "))));
        }
        result.profiles = parsed.profiles;
        return result;
    }
    result.errors.append(
        QStringLiteral("%1: unknown configuration format.").arg(QFileInfo(path).fileName()));
    return result;
}

ImportResult LegacyImporter::fromGstmDirectory(const QString& path)
{
    ImportResult result;
    QDir directory(path);
    if (!directory.exists()) {
        result.errors.append(QStringLiteral("Directory not found: %1").arg(path));
        return result;
    }
    const QStringList files =
        directory.entryList({QStringLiteral("*.gstm")}, QDir::Files, QDir::Name);
    for (const QString& name : files) {
        QFile file(directory.filePath(name));
        if (!file.open(QIODevice::ReadOnly)) {
            result.errors.append(
                QStringLiteral("%1: could not read file: %2").arg(name, file.errorString()));
            continue;
        }
        const QByteArray data = file.readAll();
        file.close();
        ImportResult parsed = fromGstmXml(data);
        for (const QString& error : parsed.errors) {
            result.errors.append(QStringLiteral("%1: %2").arg(name, error));
        }
        result.profiles.append(parsed.profiles);
    }
    if (files.isEmpty()) {
        result.errors.append(QStringLiteral("No .gstm files found in %1.").arg(path));
    }
    return result;
}

} // namespace kstm
