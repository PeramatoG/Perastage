// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <cstddef>

namespace mvr::xchange {

// Owner-thread gate. Stop drains the single command before allowing restart.
class Activity {
public:
  bool Idle() const { return state_ == State::Idle; }
  bool Stopping() const { return state_ == State::Canceling || state_ == State::Stopping; }

  bool Begin() {
    if (!Idle()) return false;
    state_ = State::Running;
    return true;
  }

  bool Accepts(std::size_t captured, std::size_t current) const {
    return state_ == State::Running && captured == current;
  }

  // True means the owner can launch shutdown immediately.
  bool RequestStop() {
    if (Stopping()) return false;
    state_ = Idle() ? State::Stopping : State::Canceling;
    return state_ == State::Stopping;
  }

  bool FinishWork() {
    if (state_ == State::Running) state_ = State::Idle;
    if (state_ != State::Canceling) return false;
    state_ = State::Stopping;
    return true;
  }

  void FinishStop() { state_ = State::Idle; }

private:
  enum class State { Idle, Running, Canceling, Stopping };
  State state_ = State::Idle;
};
} // namespace mvr::xchange
