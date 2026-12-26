// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "domain/tunnel.h"
#include "domain/validation.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;

namespace kstm::ui {

class TunnelDialog : public QDialog
{
    Q_OBJECT
  public:
    explicit TunnelDialog(QWidget* parent = nullptr);

    void setTunnel(const Tunnel& tunnel);
    Tunnel tunnel() const;
    ValidationResult validateCurrent() const;

  public slots:
    void accept() override;

  private:
    void updateTypeUi();

    QLineEdit* m_nameEdit;
    QComboBox* m_typeCombo;
    QComboBox* m_bindCombo;
    QSpinBox* m_listenPort;
    QLineEdit* m_remoteHost;
    QSpinBox* m_remotePort;
    QCheckBox* m_enabled;
    QLabel* m_explanation;
    QString m_id;
};

} // namespace kstm::ui
