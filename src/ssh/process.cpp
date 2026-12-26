// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ssh/process.h"

namespace kstm {

SshProcess::SshProcess(QObject *parent)
    : QObject(parent)
{
}

SshProcess::~SshProcess() = default;

} // namespace kstm
