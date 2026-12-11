// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <algorithm>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include "background_stop_token.h"
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace perastage {

// Owner-thread-only queue. Workers receive a stop token and own their input.
// Futures transport results and exceptions. Only the owner runs completions.
class BackgroundTasks {
public:
  ~BackgroundTasks() { Shutdown(); }

  template <class Work, class Complete>
  bool Start(Work work, Complete complete) {
    if (closed_) return false;
    using Result = std::invoke_result_t<Work, perastage::BackgroundStopToken>;
    std::packaged_task<Result(perastage::BackgroundStopToken)> job(std::move(work));
    auto result = std::make_shared<std::future<Result>>(job.get_future());
    auto task = std::make_unique<Task>();
    task->ready = [result] {
      return result->wait_for(std::chrono::seconds(0)) == std::future_status::ready;
    };
    task->complete = [result, complete = std::move(complete)]() mutable {
      complete(*result);
    };
    auto &entry = *tasks_.emplace_back(std::move(task));
    try {
      entry.thread = std::thread(std::move(job), entry.stop.GetToken());
    } catch (...) {
      tasks_.pop_back();
      throw;
    }
    return true;
  }

  bool Empty() const { return tasks_.empty(); }
  bool DeliverySuspended() const { return suspended_; }
  void SuspendDelivery() { suspended_ = true; }
  void ResumeDelivery() { suspended_ = false; }

  std::function<void()> TakeReady() {
    if (suspended_) return {};
    const auto found = std::ranges::find_if(tasks_, [](const auto &task) {
      return task->ready();
    });
    if (found == tasks_.end()) return {};
    auto task = std::move(*found);
    tasks_.erase(found);
    task->thread.join();
    // Invalidation applies even to completions already taken by the owner.
    return [lifetime = std::weak_ptr<void>(lifetime_),
            complete = std::move(task->complete)] {
      if (!lifetime.expired()) complete();
    };
  }

  void Shutdown() {
    closed_ = true;
    lifetime_.reset();
    for (auto &task : tasks_) task->stop.RequestStop();
    for (auto &task : tasks_) task->thread.join();
    tasks_.clear();
  }

private:
  struct Task {
    perastage::BackgroundStopSource stop;
    std::thread thread;
    std::function<bool()> ready;
    std::function<void()> complete;
  };
  std::vector<std::unique_ptr<Task>> tasks_;
  std::shared_ptr<void> lifetime_ = std::make_shared<int>(0);
  bool suspended_ = false;
  bool closed_ = false;
};

} // namespace perastage
