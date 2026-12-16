#pragma once
#include <wx/timer.h>
#include <wx/log.h>
#include <future>
#include <atomic>
#include <functional>
#include <thread>

// Only the timer runs UI code. The task owns its inputs and cooperatively
// stops before its page is destroyed. No events target a closing dialog.
class PreferencesTask final : private wxTimer {
public:
  ~PreferencesTask() override { Cancel(); }

  void Cancel() {
    Stop();
    canceled = true;
    if (worker.joinable())
      worker.join();
    poll = {};
  }

  template <class Work, class Done> void StartTask(Work work, Done done) {
    Cancel();
    using Result = std::invoke_result_t<Work, std::function<bool()>>;
    std::packaged_task<Result(std::function<bool()>)> task(std::move(work));
    auto result = task.get_future().share();
    canceled = false;
    worker = std::thread(std::move(task), [flag = &canceled] { return flag->load(); });
    poll = [result, done = std::move(done)]() {
      if (result.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return false;
      done(result.get());
      return true;
    };
    Start(50);
  }

private:
  void Notify() override {
    auto check = std::move(poll);
    Stop();
    try {
      if (check && !check()) {
        poll = std::move(check);
        Start(50);
      }
    } catch (const std::exception &error) {
      wxLogWarning("Preferences task failed: %s", wxString::FromUTF8(error.what()));
    }
  }
  std::atomic<bool> canceled{false};
  std::thread worker;
  std::function<bool()> poll;
};
