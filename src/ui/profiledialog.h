// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "domain/profile.h"
#include "domain/validation.h"

#include <QDialog>
#include <QList>
#include <QStringList>

class KMessageWidget;
class QCheckBox;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

namespace kstm::ui {

class ProfileDialog : public QDialog
{
    Q_OBJECT
  public:
    explicit ProfileDialog(const QStringList& existingNames, QWidget* parent = nullptr);

    void setProfile(const Profile& profile);
    Profile profile() const;
    ValidationResult validateCurrent() const;

  public slots:
    void accept() override;

  private:
    void refreshTunnelTable();
    void addTunnel();
    void editTunnel();
    void removeTunnel();
    int selectedTunnelRow() const;
    void updateRestartUi();
    void showErrors(const QStringList& errors);

    QStringList m_existingNames;
    QString m_id;
    QList<Tunnel> m_tunnels;

    KMessageWidget* m_messageWidget;
    QLineEdit* m_nameEdit;
    QLineEdit* m_hostEdit;
    QSpinBox* m_portSpin;
    QLineEdit* m_userEdit;
    QLineEdit* m_identityEdit;
    QCheckBox* m_askpassCheck;
    QCheckBox* m_acceptNewHostKeysCheck;
    QCheckBox* m_autoConnectCheck;
    QCheckBox* m_autoRestartCheck;
    QSpinBox* m_maxRestartsSpin;
    QTableWidget* m_tunnelTable;
    QPushButton* m_editTunnelButton;
    QPushButton* m_removeTunnelButton;
};

} // namespace kstm::ui
