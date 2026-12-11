// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <atomic>
#include <memory>

namespace perastage {

// Cooperative cancellation for builds that also support older Apple libc++.
class BackgroundStopToken {
public:
  bool StopRequested() const {
    return state_ && state_->load(std::memory_order_relaxed);
  }

private:
  std::shared_ptr<const std::atomic<bool>> state_;
  friend class BackgroundStopSource;
};

class BackgroundStopSource {
public:
  BackgroundStopToken GetToken() const {
    BackgroundStopToken token;
    token.state_ = state_;
    return token;
  }
  void RequestStop() const { state_->store(true, std::memory_order_relaxed); }

private:
  std::shared_ptr<std::atomic<bool>> state_ = std::make_shared<std::atomic<bool>>(false);
};

} // namespace perastage
