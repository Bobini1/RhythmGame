#pragma once

#include "arena/ArenaScheduler.h"

#include <QPointer>
#include <QVector>

#include <algorithm>
#include <limits>
#include <utility>

namespace arena::test {

class FakeArenaScheduler final : public ArenaScheduler
{
  public:
    using ArenaScheduler::ArenaScheduler;

    [[nodiscard]] auto monotonicNowMs() const -> qint64 override
    {
        return nowMs;
    }

    [[nodiscard]] auto scheduleOnce(qint64 delayMs,
                                    QObject* context,
                                    std::function<void()> callback)
      -> TaskId override
    {
        if (delayMs < 0 || context == nullptr || !callback ||
            delayMs > (std::numeric_limits<qint64>::max)() - nowMs) {
            return InvalidTaskId;
        }
        const auto id = nextId++;
        tasks.push_back({ id, nowMs + delayMs, context, std::move(callback) });
        return id;
    }

    void cancel(TaskId taskId) override
    {
        if (taskId == InvalidTaskId) {
            return;
        }
        const auto firstRemoved =
          std::ranges::remove_if(tasks, [taskId](const Task& task) {
              return task.id == taskId;
          }).begin();
        tasks.erase(firstRemoved, tasks.end());
    }

    void advanceBy(qint64 milliseconds)
    {
        if (milliseconds >= 0 &&
            milliseconds <= (std::numeric_limits<qint64>::max)() - nowMs) {
            advanceTo(nowMs + milliseconds);
        }
    }

    void advanceTo(qint64 targetMs)
    {
        if (targetMs < nowMs) {
            return;
        }
        while (true) {
            auto next = std::ranges::min_element(
              tasks, [](const Task& lhs, const Task& rhs) {
                  return std::pair{ lhs.dueMs, lhs.id } <
                         std::pair{ rhs.dueMs, rhs.id };
              });
            if (next == tasks.end() || next->dueMs > targetMs) {
                break;
            }
            auto task = std::move(*next);
            tasks.erase(next);
            nowMs = task.dueMs;
            if (task.context) {
                task.callback();
            }
        }
        nowMs = targetMs;
    }

    void setNowWithoutRunningTasks(qint64 targetMs)
    {
        if (targetMs >= nowMs) {
            nowMs = targetMs;
        }
    }

    auto runNextAtCurrentTime() -> bool
    {
        const auto next =
          std::ranges::min_element(tasks, [](const Task& lhs, const Task& rhs) {
              return std::pair{ lhs.dueMs, lhs.id } <
                     std::pair{ rhs.dueMs, rhs.id };
          });
        if (next == tasks.end() || next->dueMs > nowMs) {
            return false;
        }
        auto task = std::move(*next);
        tasks.erase(next);
        if (task.context) {
            task.callback();
        }
        return true;
    }

    [[nodiscard]] auto pendingCount() const -> qsizetype
    {
        return tasks.size();
    }

  private:
    struct Task
    {
        TaskId id;
        qint64 dueMs;
        QPointer<QObject> context;
        std::function<void()> callback;
    };

    qint64 nowMs{};
    TaskId nextId{ 1 };
    QVector<Task> tasks{};
};

} // namespace arena::test
