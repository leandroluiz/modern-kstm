// SPDX-FileCopyrightText: 2026 KSTM Modern contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ssh/scheduler.h"

namespace kstm {

Scheduler::Scheduler(QObject *parent)
    : QObject(parent)
{
}

Scheduler::~Scheduler() = default;

QtScheduler::QtScheduler(QObject *parent)
    : Scheduler(parent)
{
}

QtScheduler::~QtScheduler()
{
    for (QTimer *timer : std::as_const(m_timers)) {
        timer->stop();
        delete timer;
    }
    m_timers.clear();
}

int QtScheduler::schedule(int delayMs, std::function<void()> callback)
{
    const int token = m_nextToken++;
    auto *timer = new QTimer(this);
    timer->setSingleShot(true);
    m_timers.insert(token, timer);
    connect(timer, &QTimer::timeout, this, [this, token, callback = std::move(callback)]() mutable {
        if (QTimer *expired = m_timers.take(token)) {
            expired->deleteLater();
        }
        if (callback) {
            callback();
        }
    });
    timer->start(delayMs);
    return token;
}

void QtScheduler::cancel(int token)
{
    if (QTimer *timer = m_timers.take(token)) {
        timer->stop();
        timer->deleteLater();
    }
}

} // namespace kstm
