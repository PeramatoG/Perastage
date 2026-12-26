#pragma once

#include <functional>
#include <utility>

namespace local_access {
enum class State { Disabled, Listening, Unavailable };

// Session consent is deliberately outside the serialized preferences and scene.
class Session {
public:
  using Switch = std::function<bool(bool)>;
  void Bind(Switch handler) { handler_ = std::move(handler); }
  State Current() const { return state_; }
  bool Set(bool enable) {
    if (enable == (state_ == State::Listening)) {
      if (!enable) state_ = State::Disabled;
      return true;
    }
    if (!handler_ || !handler_(enable)) {
      if (enable) state_ = State::Unavailable;
      return false;
    }
    state_ = enable ? State::Listening : State::Disabled;
    return true;
  }
private:
  State state_ = State::Disabled;
  Switch handler_;
};
} // namespace local_access
