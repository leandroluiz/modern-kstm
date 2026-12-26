// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/tunneldialog.h"

#include "ui/stateutils.h"

#include <KLocalizedString>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QSpinBox>
#include <QUuid>
#include <QVBoxLayout>

namespace kstm::ui {

TunnelDialog::TunnelDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(i18n("Tunnel"));
    setModal(true);
    resize(480, 360);

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;

    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setObjectName(QStringLiteral("nameEdit"));
    m_nameEdit->setPlaceholderText(i18n("e.g. Web server"));
    form->addRow(i18n("Name:"), m_nameEdit);

    m_typeCombo = new QComboBox(this);
    m_typeCombo->setObjectName(QStringLiteral("typeCombo"));
    m_typeCombo->addItem(tunnelTypeDisplayName(TunnelType::Local),
                         static_cast<int>(TunnelType::Local));
    m_typeCombo->addItem(tunnelTypeDisplayName(TunnelType::Remote),
                         static_cast<int>(TunnelType::Remote));
    m_typeCombo->addItem(tunnelTypeDisplayName(TunnelType::Dynamic),
                         static_cast<int>(TunnelType::Dynamic));
    form->addRow(i18n("Type:"), m_typeCombo);

    m_explanation = new QLabel(this);
    m_explanation->setObjectName(QStringLiteral("explanationLabel"));
    m_explanation->setWordWrap(true);
    form->addRow(QString(), m_explanation);

    m_bindCombo = new QComboBox(this);
    m_bindCombo->setObjectName(QStringLiteral("bindCombo"));
    m_bindCombo->setEditable(true);
    m_bindCombo->addItems({QStringLiteral("127.0.0.1"), QStringLiteral("localhost"),
                           QStringLiteral("0.0.0.0"), QStringLiteral("::1"), QStringLiteral("*")});
    m_bindCombo->setToolTip(
        i18n("Address where the tunnel listens. 127.0.0.1 keeps it local to this computer."));
    form->addRow(i18n("Listen address:"), m_bindCombo);

    m_listenPort = new QSpinBox(this);
    m_listenPort->setObjectName(QStringLiteral("listenPortSpin"));
    m_listenPort->setRange(1, 65535);
    m_listenPort->setValue(8080);
    form->addRow(i18n("Listen port:"), m_listenPort);

    m_remoteHost = new QLineEdit(this);
    m_remoteHost->setObjectName(QStringLiteral("remoteHostEdit"));
    m_remoteHost->setPlaceholderText(QStringLiteral("localhost"));
    form->addRow(i18n("Destination host:"), m_remoteHost);

    m_remotePort = new QSpinBox(this);
    m_remotePort->setObjectName(QStringLiteral("remotePortSpin"));
    m_remotePort->setRange(1, 65535);
    m_remotePort->setValue(80);
    form->addRow(i18n("Destination port:"), m_remotePort);

    m_enabled = new QCheckBox(i18n("Enable this tunnel"), this);
    m_enabled->setObjectName(QStringLiteral("enabledCheck"));
    m_enabled->setChecked(true);
    form->addRow(QString(), m_enabled);

    layout->addLayout(form);
    layout->addStretch();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &TunnelDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &TunnelDialog::reject);
    layout->addWidget(buttons);

    connect(m_typeCombo, &QComboBox::currentIndexChanged, this, [this]() { updateTypeUi(); });
    updateTypeUi();
}

void TunnelDialog::setTunnel(const Tunnel& tunnel)
{
    m_id = tunnel.id;
    m_nameEdit->setText(tunnel.name);
    const int index = m_typeCombo->findData(static_cast<int>(tunnel.type));
    m_typeCombo->setCurrentIndex(index >= 0 ? index : 0);
    m_bindCombo->setCurrentText(tunnel.bindAddress);
    m_listenPort->setValue(tunnel.listenPort > 0 ? tunnel.listenPort : 8080);
    m_remoteHost->setText(tunnel.remoteHost);
    m_remotePort->setValue(tunnel.remotePort > 0 ? tunnel.remotePort : 80);
    m_enabled->setChecked(tunnel.enabled);
    updateTypeUi();
}

Tunnel TunnelDialog::tunnel() const
{
    Tunnel result;
    result.id = m_id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : m_id;
    result.name = m_nameEdit->text().trimmed();
    result.type = static_cast<TunnelType>(m_typeCombo->currentData().toInt());
    result.bindAddress = m_bindCombo->currentText().trimmed();
    result.listenPort = m_listenPort->value();
    if (result.type == TunnelType::Dynamic) {
        result.remoteHost.clear();
        result.remotePort = 0;
    } else {
        result.remoteHost = m_remoteHost->text().trimmed();
        result.remotePort = m_remotePort->value();
    }
    result.enabled = m_enabled->isChecked();
    return result;
}

ValidationResult TunnelDialog::validateCurrent() const
{
    return validateTunnel(tunnel());
}

void TunnelDialog::updateTypeUi()
{
    const auto type = static_cast<TunnelType>(m_typeCombo->currentData().toInt());
    const bool dynamic = type == TunnelType::Dynamic;
    m_remoteHost->setEnabled(!dynamic);
    m_remotePort->setEnabled(!dynamic);

    switch (type) {
    case TunnelType::Local:
        m_explanation->setText(
            i18n("Forwards a port on this computer through the SSH server to a destination "
                 "reachable from the server."));
        break;
    case TunnelType::Remote:
        m_explanation->setText(
            i18n("Forwards a port on the SSH server to a destination reachable from this "
                 "computer."));
        break;
    case TunnelType::Dynamic:
        m_explanation->setText(
            i18n("Starts a local SOCKS5 proxy on the listen address. No destination host is "
                 "needed."));
        break;
    }
}

void TunnelDialog::accept()
{
    const ValidationResult result = validateCurrent();
    if (!result.isValid()) {
        QMessageBox::warning(this, i18n("Invalid tunnel"), result.errors.join(QLatin1Char('\n')));
        return;
    }
    QDialog::accept();
}

} // namespace kstm::ui
