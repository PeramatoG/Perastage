#pragma once

#include <atomic>

namespace perastage::local_ipc {
// Only the transport reads Stopping() off the GUI thread. Each new listener
// gets a fresh gate so stale CallAfter events cannot target a later session.
class DispatchGate {
public:
  bool Stopping() const { return stopping_.load(); }
  bool Busy() const { return busy_; }
  void Stop() { stopping_ = true; }

  template <typename Callback> void Run(Callback callback) {
    if (Stopping() || busy_) return;
    struct Reset {
      bool &flag;
      ~Reset() { flag = false; }
    } reset{busy_};
    busy_ = true;
    callback();
  }

private:
  std::atomic<bool> stopping_{false};
  bool busy_ = false;
};
} // namespace perastage::local_ipc
