// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <chrono>
#include <functional>
#include <sstream>
#include <utility>

namespace project_save {
enum class Stage { Config, Prepare, Repair, Xml, Project, Resources, Validate, Archive, Write, Finalize };
using Notify = std::function<void(Stage, std::size_t, std::size_t)>;

// Scope progress to this synchronous call chain. Other threads and standalone
// exports cannot send updates to a window owned by the saving thread.
class Observer {
public:
  explicit Observer(Notify notify) : notify_(std::move(notify)), previous_(current_) {
    current_ = this;
  }
  Observer(const Observer &) = delete;
  ~Observer() { current_ = previous_; }
  static void Send(Stage stage, std::size_t done, std::size_t total) {
    if (current_) current_->notify_(stage, done, total);
  }
private:
  Notify notify_;
  Observer *previous_;
  static inline thread_local Observer *current_ = nullptr;
};

class Timings {
  using Clock = std::chrono::steady_clock;
  static inline thread_local Timings *current_ = nullptr;
  Timings *previous_ = current_;
  Clock::time_point start_ = Clock::now();
  Stage stage_ = Stage::Config;
  std::ostringstream phases_;

  void Finish(Clock::time_point now) {
    static constexpr const char *names[] = {"config", "prepare", "repair", "xml",
        "projection", "resources", "validation", "mvrWrite", "pstgWrite", "finalize"};
    phases_ << ' ' << names[static_cast<int>(stage_)] << '='
            << std::chrono::duration_cast<std::chrono::milliseconds>(now - start_).count();
    start_ = now;
  }
public:
  Timings() { current_ = this; }
  ~Timings() { current_ = previous_; }
  std::string Summary() { Finish(Clock::now()); return phases_.str(); }
  static void Report(Stage stage, std::size_t done = 0, std::size_t total = 0) {
    if (!current_) return;
    if (stage != current_->stage_) {
      current_->Finish(Clock::now());
      current_->stage_ = stage;
    }
    Observer::Send(stage, done, total);
  }
};
} // namespace project_save
