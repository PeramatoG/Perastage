#include "background_tasks.h"
#include "../gui/mvrxchange/mvr_xchange_activity.h"

#include <future>
#include <stdexcept>
#include <thread>

namespace {
void Require(bool condition) {
  if (!condition) throw std::runtime_error("Background task contract failed");
}

std::function<void()> AwaitCompletion(perastage::BackgroundTasks &owner) {
  while (!owner.Empty()) {
    if (auto complete = owner.TakeReady()) return complete;
    std::this_thread::yield();
  }
  throw std::runtime_error("Missing background task completion");
}

void CheckCompletionAndOwnerInvalidation() {
  int result = 0;
  auto work = [](perastage::BackgroundStopToken) { return 7; };
  auto complete = [&](std::future<int> &value) { result = value.get(); };

  perastage::BackgroundTasks owner;
  Require(owner.Start(work, complete));
  AwaitCompletion(owner)();
  Require(result == 7);

  std::function<void()> queued;
  {
    perastage::BackgroundTasks closingOwner;
    Require(closingOwner.Start(work, complete));
    queued = AwaitCompletion(closingOwner);
  }
  result = 0;
  queued();
  Require(result == 0);
}

void CheckCancellationWhilePending() {
  std::promise<void> started;
  std::promise<void> stopped;
  bool dispatched = false;
  auto work = [&](perastage::BackgroundStopToken stop) {
    started.set_value();
    while (!stop.StopRequested()) std::this_thread::yield();
    stopped.set_value();
  };
  auto complete = [&](std::future<void> &) { dispatched = true; };
  {
    perastage::BackgroundTasks owner;
    Require(owner.Start(work, complete));
    started.get_future().get();
    owner.Shutdown();
    Require(owner.Empty());
    Require(!owner.Start(work, complete));
  }
  stopped.get_future().get();
  Require(!dispatched);
}

void CheckExchangeStopAndRestart() {
  perastage::BackgroundTasks owner;
  mvr::xchange::Activity activity;
  int imports = 0;
  auto start = [&](std::size_t current) {
    Require(activity.Begin());
    Require(!activity.Begin());
    Require(owner.Start([](auto) { return 7u; }, [&, current](auto &result) {
      if (activity.Accepts(result.get(), current)) ++imports;
    }));
    return AwaitCompletion(owner);
  };
  auto queued = start(7);
  Require(!activity.RequestStop() && !activity.RequestStop());
  queued();
  Require(imports == 0 && activity.FinishWork());
  Require(!activity.Begin() && !activity.RequestStop());
  activity.FinishStop();
  start(8)();
  Require(imports == 0 && !activity.FinishWork());
  start(7)();
  Require(imports == 1 && !activity.FinishWork());
  Require(activity.RequestStop() && !activity.RequestStop());
}

void CheckCanceledCloseResumesDelivery() {
  perastage::BackgroundTasks owner;
  std::promise<void> updateRequested;
  std::promise<void> updateResponse;
  auto response = updateResponse.get_future();
  bool delivered = false;
  Require(owner.Start(
      [&updateRequested, response = std::move(response)](
          perastage::BackgroundStopToken stop) mutable {
        updateRequested.set_value();
        response.get();
        return !stop.StopRequested();
      },
      [&](std::future<bool> &result) { delivered = result.get(); }));

  updateRequested.get_future().get();
  owner.SuspendDelivery();
  updateResponse.set_value();
  Require(owner.DeliverySuspended() && !owner.TakeReady() && !owner.Empty());
  owner.ResumeDelivery();
  AwaitCompletion(owner)();
  Require(delivered);
}

void CheckExceptionAndRepeatedUse() {
  for (int attempt = 0; attempt < 8; ++attempt) {
    perastage::BackgroundTasks owner;
    bool caught = false;
    Require(owner.Start(
        [](perastage::BackgroundStopToken) { throw std::logic_error("worker error"); },
        [&](std::future<void> &future) {
          try {
            future.get();
          } catch (const std::logic_error &) {
            caught = true;
          }
        }));
    AwaitCompletion(owner)();
    Require(caught);
  }
}
} // namespace

int main() {
  CheckCompletionAndOwnerInvalidation();
  CheckCancellationWhilePending();
  CheckExchangeStopAndRestart();
  CheckCanceledCloseResumesDelivery();
  CheckExceptionAndRepeatedUse();
}
