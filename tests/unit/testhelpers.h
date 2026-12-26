// SPDX-FileCopyrightText: 2026 Modern KSTM contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ssh/process.h"
#include "ssh/scheduler.h"

#include <QHash>
#include <QList>
#include <QMap>
#include <functional>
#include <memory>

namespace kstm::test {

class FakeProcess : public SshProcess
{
  public:
    explicit FakeProcess(QObject* parent = nullptr) : SshProcess(parent) {}

    void start(const SshCommand& command) override
    {
        startCount++;
        lastCommand = command;
        running = true;
    }

    void terminate() override
    {
        terminateCount++;
    }
    void kill() override
    {
        killCount++;
    }

    bool isRunning() const override
    {
        return running;
    }

    void emitStarted()
    {
        running = true;
        emit started();
    }

    void emitFinished(int exitCode, bool crashed = false)
    {
        running = false;
        emit finished(exitCode, crashed);
    }

    void emitFailedToStart(const QString& error)
    {
        running = false;
        emit failedToStart(error);
    }

    void emitStderr(const QString& text)
    {
        emit standardError(text);
    }

    int startCount = 0;
    int terminateCount = 0;
    int killCount = 0;
    bool running = false;
    SshCommand lastCommand;
};

class FakeScheduler : public Scheduler
{
  public:
    explicit FakeScheduler(QObject* parent = nullptr) : Scheduler(parent) {}

    int schedule(int delayMs, std::function<void()> callback) override
    {
        const int token = nextToken++;
        entries.insert(token, Entry{delayMs, std::move(callback)});
        return token;
    }

    void cancel(int token) override
    {
        entries.remove(token);
    }

    int pendingCount() const
    {
        return static_cast<int>(entries.size());
    }

    int lastDelay() const
    {
        if (entries.isEmpty()) {
            return -1;
        }
        return entries.last().delayMs;
    }

    int firstDelay() const
    {
        if (entries.isEmpty()) {
            return -1;
        }
        return entries.first().delayMs;
    }

    // Fires the most recently scheduled timer and removes it.
    void fireLast()
    {
        if (entries.isEmpty()) {
            return;
        }
        const int token = entries.lastKey();
        auto callback = entries.take(token).callback;
        if (callback) {
            callback();
        }
    }

    // Fires the oldest scheduled timer and removes it.
    void fireFirst()
    {
        if (entries.isEmpty()) {
            return;
        }
        const int token = entries.firstKey();
        auto callback = entries.take(token).callback;
        if (callback) {
            callback();
        }
    }

  private:
    struct Entry
    {
        int delayMs;
        std::function<void()> callback;
    };

    int nextToken = 1;
    QMap<int, Entry> entries;
};

} // namespace kstm::test
