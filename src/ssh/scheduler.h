// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QHash>
#include <QObject>
#include <QTimer>
#include <functional>

namespace kstm {

class Scheduler : public QObject
{
    Q_OBJECT
  public:
    explicit Scheduler(QObject* parent = nullptr);
    ~Scheduler() override;

    virtual int schedule(int delayMs, std::function<void()> callback) = 0;
    virtual void cancel(int token) = 0;
};

class QtScheduler : public Scheduler
{
    Q_OBJECT
  public:
    explicit QtScheduler(QObject* parent = nullptr);
    ~QtScheduler() override;

    int schedule(int delayMs, std::function<void()> callback) override;
    void cancel(int token) override;

  private:
    int m_nextToken = 1;
    QHash<int, QTimer*> m_timers;
};

} // namespace kstm
