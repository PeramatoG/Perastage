#pragma once

#include <filesystem>
#include <functional>
#include <utility>

namespace local_access {
struct Grants { bool edit{}, catalog{}; };
enum class State { Disabled, Listening, Unavailable };

// Session consent is deliberately outside the serialized preferences and scene.
class Session {
public:
  using Switch = std::function<bool(bool)>;
  using Pair = std::function<bool(const std::filesystem::path &, Grants)>;
  void Bind(Switch handler, Pair pair = {}) {
    Revoke();
    handler_ = std::move(handler);
    pair_ = std::move(pair);
  }
  void Revoke() {
    if (!file_.empty() && pair_) pair_({}, {});
    file_.clear();
    grants_ = {};
  }
  bool Authorize(const std::filesystem::path &file, Grants grants) {
    Revoke();
    if (state_ != State::Listening || file.empty() || !pair_ || !pair_(file, grants)) return false;
    file_ = file;
    grants_ = grants;
    return true;
  }
  const auto &File() const { return file_; }
  Grants Permissions() const { return grants_; }
  State Current() const { return state_; }
  bool Set(bool enable) {
    if (!enable) Revoke();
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
  Pair pair_;
  std::filesystem::path file_;
  Grants grants_;
};
} // namespace local_access
