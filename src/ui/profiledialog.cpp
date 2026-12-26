// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/profiledialog.h"

#include "ui/stateutils.h"
#include "ui/tunneldialog.h"

#include <KLocalizedString>
#include <KMessageWidget>

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QUuid>
#include <QVBoxLayout>

namespace kstm::ui {

ProfileDialog::ProfileDialog(const QStringList& existingNames, QWidget* parent)
    : QDialog(parent), m_existingNames(existingNames),
      m_id(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    setWindowTitle(i18n("Profile"));
    setModal(true);
    resize(720, 560);

    auto* layout = new QVBoxLayout(this);

    m_messageWidget = new KMessageWidget(this);
    m_messageWidget->setObjectName(QStringLiteral("messageWidget"));
    m_messageWidget->setMessageType(KMessageWidget::Error);
    m_messageWidget->setCloseButtonVisible(true);
    m_messageWidget->hide();
    layout->addWidget(m_messageWidget);

    auto* tabs = new QTabWidget(this);
    layout->addWidget(tabs);

    // Connection tab
    auto* connectionTab = new QWidget(this);
    auto* connectionLayout = new QVBoxLayout(connectionTab);
    auto* connectionForm = new QFormLayout;

    m_nameEdit = new QLineEdit(connectionTab);
    m_nameEdit->setObjectName(QStringLiteral("nameEdit"));
    m_nameEdit->setPlaceholderText(i18n("e.g. Production server"));
    connectionForm->addRow(i18n("Name:"), m_nameEdit);

    m_hostEdit = new QLineEdit(connectionTab);
    m_hostEdit->setObjectName(QStringLiteral("hostEdit"));
    m_hostEdit->setPlaceholderText(i18n("hostname, IP address or ~/.ssh/config alias"));
    connectionForm->addRow(i18n("Host:"), m_hostEdit);

    m_portSpin = new QSpinBox(connectionTab);
    m_portSpin->setObjectName(QStringLiteral("portSpin"));
    m_portSpin->setRange(0, 65535);
    m_portSpin->setSpecialValueText(i18n("SSH default"));
    m_portSpin->setValue(0);
    m_portSpin->setToolTip(i18n("Leave at SSH default to use the port from ~/.ssh/config."));
    connectionForm->addRow(i18n("Port:"), m_portSpin);

    m_userEdit = new QLineEdit(connectionTab);
    m_userEdit->setObjectName(QStringLiteral("userEdit"));
    m_userEdit->setPlaceholderText(i18n("optional; empty uses your SSH configuration"));
    connectionForm->addRow(i18n("User:"), m_userEdit);

    connectionLayout->addLayout(connectionForm);
    auto* connectionHint =
        new QLabel(i18n("Empty user, port and identity fields let OpenSSH use ~/.ssh/config. "
                        "Modern KSTM does not store passwords or private keys."),
                   connectionTab);
    connectionHint->setWordWrap(true);
    connectionLayout->addWidget(connectionHint);
    connectionLayout->addStretch();
    tabs->addTab(connectionTab, i18n("Connection"));

    // Tunnels tab
    auto* tunnelsTab = new QWidget(this);
    auto* tunnelsLayout = new QVBoxLayout(tunnelsTab);
    m_tunnelTable = new QTableWidget(tunnelsTab);
    m_tunnelTable->setObjectName(QStringLiteral("tunnelTable"));
    m_tunnelTable->setColumnCount(5);
    m_tunnelTable->setHorizontalHeaderLabels(
        {i18n("Name"), i18n("Type"), i18n("Listen"), i18n("Destination"), i18n("Enabled")});
    m_tunnelTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tunnelTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tunnelTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tunnelTable->verticalHeader()->setVisible(false);
    m_tunnelTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tunnelTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tunnelTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tunnelTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_tunnelTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    tunnelsLayout->addWidget(m_tunnelTable, 1);

    auto* tunnelButtons = new QHBoxLayout;
    auto* addButton = new QPushButton(i18n("Add..."), tunnelsTab);
    addButton->setObjectName(QStringLiteral("addTunnelButton"));
    m_editTunnelButton = new QPushButton(i18n("Edit..."), tunnelsTab);
    m_editTunnelButton->setObjectName(QStringLiteral("editTunnelButton"));
    m_removeTunnelButton = new QPushButton(i18n("Remove"), tunnelsTab);
    m_removeTunnelButton->setObjectName(QStringLiteral("removeTunnelButton"));
    tunnelButtons->addWidget(addButton);
    tunnelButtons->addWidget(m_editTunnelButton);
    tunnelButtons->addWidget(m_removeTunnelButton);
    tunnelButtons->addStretch();
    tunnelsLayout->addLayout(tunnelButtons);
    tabs->addTab(tunnelsTab, i18n("Tunnels"));

    connect(addButton, &QPushButton::clicked, this, &ProfileDialog::addTunnel);
    connect(m_editTunnelButton, &QPushButton::clicked, this, &ProfileDialog::editTunnel);
    connect(m_removeTunnelButton, &QPushButton::clicked, this, &ProfileDialog::removeTunnel);
    connect(m_tunnelTable, &QTableWidget::cellDoubleClicked, this,
            [this](int, int) { editTunnel(); });
    connect(m_tunnelTable, &QTableWidget::itemSelectionChanged, this, [this]() {
        const bool hasSelection = selectedTunnelRow() >= 0;
        m_editTunnelButton->setEnabled(hasSelection);
        m_removeTunnelButton->setEnabled(hasSelection);
    });

    // Advanced tab
    auto* advancedTab = new QWidget(this);
    auto* advancedLayout = new QVBoxLayout(advancedTab);
    auto* advancedForm = new QFormLayout;

    auto* identityRow = new QWidget(advancedTab);
    auto* identityLayout = new QHBoxLayout(identityRow);
    identityLayout->setContentsMargins(0, 0, 0, 0);
    m_identityEdit = new QLineEdit(identityRow);
    m_identityEdit->setObjectName(QStringLiteral("identityEdit"));
    m_identityEdit->setPlaceholderText(i18n("optional; e.g. ~/.ssh/id_ed25519"));
    auto* browseButton = new QPushButton(i18n("Browse..."), identityRow);
    identityLayout->addWidget(m_identityEdit, 1);
    identityLayout->addWidget(browseButton);
    advancedForm->addRow(i18n("Identity file:"), identityRow);
    connect(browseButton, &QPushButton::clicked, this, [this]() {
        const QString path = QFileDialog::getOpenFileName(this, i18n("Select identity file"),
                                                          QDir::homePath(), i18n("All files (*)"));
        if (!path.isEmpty()) {
            m_identityEdit->setText(path);
        }
    });

    m_askpassCheck = new QCheckBox(i18n("Use ksshaskpass for password prompts"), advancedTab);
    m_askpassCheck->setObjectName(QStringLiteral("askpassCheck"));
    m_askpassCheck->setChecked(true);
    m_askpassCheck->setToolTip(
        i18n("If ksshaskpass is installed, OpenSSH can show a KDE password dialog. "
             "No password is stored by Modern KSTM."));
    advancedForm->addRow(QString(), m_askpassCheck);

    m_acceptNewHostKeysCheck =
        new QCheckBox(i18n("Accept new host keys automatically (accept-new)"), advancedTab);
    m_acceptNewHostKeysCheck->setObjectName(QStringLiteral("acceptNewHostKeysCheck"));
    m_acceptNewHostKeysCheck->setToolTip(
        i18n("Trust a host key on first use. Changed host keys are always rejected."));
    advancedForm->addRow(QString(), m_acceptNewHostKeysCheck);

    m_autoConnectCheck =
        new QCheckBox(i18n("Connect automatically when Modern KSTM starts"), advancedTab);
    m_autoConnectCheck->setObjectName(QStringLiteral("autoConnectCheck"));
    advancedForm->addRow(QString(), m_autoConnectCheck);

    m_autoRestartCheck =
        new QCheckBox(i18n("Reconnect automatically after an unexpected exit"), advancedTab);
    m_autoRestartCheck->setObjectName(QStringLiteral("autoRestartCheck"));
    advancedForm->addRow(QString(), m_autoRestartCheck);

    m_maxRestartsSpin = new QSpinBox(advancedTab);
    m_maxRestartsSpin->setObjectName(QStringLiteral("maxRestartsSpin"));
    m_maxRestartsSpin->setRange(0, 100);
    m_maxRestartsSpin->setValue(3);
    advancedForm->addRow(i18n("Maximum restart attempts:"), m_maxRestartsSpin);

    advancedLayout->addLayout(advancedForm);
    advancedLayout->addStretch();
    tabs->addTab(advancedTab, i18n("Advanced"));

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &ProfileDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &ProfileDialog::reject);
    layout->addWidget(buttons);

    connect(m_autoRestartCheck, &QCheckBox::toggled, this, [this]() { updateRestartUi(); });
    updateRestartUi();
    refreshTunnelTable();
}

void ProfileDialog::setProfile(const Profile& profile)
{
    m_id = profile.id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : profile.id;
    m_nameEdit->setText(profile.name);
    m_hostEdit->setText(profile.host);
    m_portSpin->setValue(profile.port);
    m_userEdit->setText(profile.user);
    m_identityEdit->setText(profile.identityFile);
    m_askpassCheck->setChecked(profile.askpass);
    m_acceptNewHostKeysCheck->setChecked(profile.acceptNewHostKeys);
    m_autoConnectCheck->setChecked(profile.autoConnect);
    m_autoRestartCheck->setChecked(profile.autoRestart);
    m_maxRestartsSpin->setValue(profile.maxRestarts);
    m_tunnels = profile.tunnels;
    updateRestartUi();
    refreshTunnelTable();
}

Profile ProfileDialog::profile() const
{
    Profile result;
    result.id = m_id;
    result.name = m_nameEdit->text().trimmed();
    result.host = m_hostEdit->text().trimmed();
    result.port = m_portSpin->value();
    result.user = m_userEdit->text().trimmed();
    result.identityFile = m_identityEdit->text().trimmed();
    result.askpass = m_askpassCheck->isChecked();
    result.acceptNewHostKeys = m_acceptNewHostKeysCheck->isChecked();
    result.autoConnect = m_autoConnectCheck->isChecked();
    result.autoRestart = m_autoRestartCheck->isChecked();
    result.maxRestarts = m_maxRestartsSpin->value();
    result.tunnels = m_tunnels;
    return result;
}

ValidationResult ProfileDialog::validateCurrent() const
{
    ValidationResult result = validateProfile(profile());
    const QString name = profile().name.trimmed();
    for (const QString& existing : m_existingNames) {
        if (existing.trimmed().compare(name, Qt::CaseInsensitive) == 0) {
            result.errors.append(
                QStringLiteral("A profile named \"%1\" already exists.").arg(name));
            break;
        }
    }
    return result;
}

void ProfileDialog::accept()
{
    const ValidationResult result = validateCurrent();
    if (!result.isValid()) {
        showErrors(result.errors);
        return;
    }
    if (!result.warnings.isEmpty()) {
        const auto answer =
            QMessageBox::question(this, i18n("Warnings"),
                                  result.warnings.join(QLatin1Char('\n')) + QStringLiteral("\n\n") +
                                      i18n("Do you want to continue?"),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            return;
        }
    }
    QDialog::accept();
}

void ProfileDialog::refreshTunnelTable()
{
    m_tunnelTable->setRowCount(static_cast<int>(m_tunnels.size()));
    for (int row = 0; row < static_cast<int>(m_tunnels.size()); ++row) {
        const Tunnel& tunnel = m_tunnels.at(row);
        auto* nameItem = new QTableWidgetItem(tunnel.name);
        auto* typeItem = new QTableWidgetItem(tunnelTypeDisplayName(tunnel.type));
        auto* listenItem = new QTableWidgetItem(
            QStringLiteral("%1:%2").arg(tunnel.bindAddress).arg(tunnel.listenPort));
        QString destination;
        if (tunnel.type == TunnelType::Dynamic) {
            destination = i18n("SOCKS proxy");
        } else {
            destination = QStringLiteral("%1:%2").arg(tunnel.remoteHost).arg(tunnel.remotePort);
        }
        auto* destinationItem = new QTableWidgetItem(destination);
        auto* enabledItem = new QTableWidgetItem(tunnel.enabled ? i18n("Yes") : i18n("No"));
        m_tunnelTable->setItem(row, 0, nameItem);
        m_tunnelTable->setItem(row, 1, typeItem);
        m_tunnelTable->setItem(row, 2, listenItem);
        m_tunnelTable->setItem(row, 3, destinationItem);
        m_tunnelTable->setItem(row, 4, enabledItem);
    }
    const bool hasSelection = selectedTunnelRow() >= 0;
    m_editTunnelButton->setEnabled(hasSelection);
    m_removeTunnelButton->setEnabled(hasSelection);
}

int ProfileDialog::selectedTunnelRow() const
{
    const QList<QTableWidgetItem*> selected = m_tunnelTable->selectedItems();
    if (selected.isEmpty()) {
        return -1;
    }
    return selected.first()->row();
}

void ProfileDialog::addTunnel()
{
    TunnelDialog dialog(this);
    Tunnel initial;
    initial.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    initial.name = i18n("Tunnel %1").arg(m_tunnels.size() + 1);
    initial.remoteHost = QStringLiteral("localhost");
    dialog.setTunnel(initial);
    if (dialog.exec() == QDialog::Accepted) {
        m_tunnels.append(dialog.tunnel());
        refreshTunnelTable();
        m_tunnelTable->selectRow(static_cast<int>(m_tunnels.size()) - 1);
    }
}

void ProfileDialog::editTunnel()
{
    const int row = selectedTunnelRow();
    if (row < 0 || row >= m_tunnels.size()) {
        return;
    }
    TunnelDialog dialog(this);
    dialog.setTunnel(m_tunnels.at(row));
    if (dialog.exec() == QDialog::Accepted) {
        m_tunnels[row] = dialog.tunnel();
        refreshTunnelTable();
        m_tunnelTable->selectRow(row);
    }
}

void ProfileDialog::removeTunnel()
{
    const int row = selectedTunnelRow();
    if (row < 0 || row >= m_tunnels.size()) {
        return;
    }
    m_tunnels.removeAt(row);
    refreshTunnelTable();
}

void ProfileDialog::updateRestartUi()
{
    m_maxRestartsSpin->setEnabled(m_autoRestartCheck->isChecked());
}

void ProfileDialog::showErrors(const QStringList& errors)
{
    m_messageWidget->setText(errors.join(QLatin1Char('\n')));
    m_messageWidget->setMessageType(KMessageWidget::Error);
    m_messageWidget->show();
}

} // namespace kstm::ui
