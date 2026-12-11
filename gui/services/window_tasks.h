// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "background_tasks.h"
#include <string>
#include <wx/timer.h>

namespace gui {

template <class Result>
Result ReadTaskResult(std::future<Result> &future, std::string Result::*errorField) {
  try {
    return future.get();
  } catch (const std::exception &error) {
    Result failure;
    failure.*errorField = error.what();
    return failure;
  } catch (...) {
    Result failure;
    failure.*errorField = "Unexpected background task failure.";
    return failure;
  }
}

// A GUI-owned timer collects completions only while background work is pending.
class WindowTasks final : private wxEvtHandler {
public:
  WindowTasks();
  ~WindowTasks() override;

  template <class Work, class Complete>
  bool Start(Work work, Complete complete) {
    try {
      if (!tasks_.Start(std::move(work), complete)) return false;
    } catch (...) {
      std::promise<std::invoke_result_t<Work, perastage::BackgroundStopToken>> failure;
      auto result = failure.get_future();
      failure.set_exception(std::current_exception());
      complete(result);
      return false;
    }
    ResumeTimer();
    return true;
  }

  void Suspend();
  void Resume();
  void Shutdown();

private:
  void ResumeTimer();
  void OnTimer(wxTimerEvent &);

  perastage::BackgroundTasks tasks_;
  wxTimer timer_;
  std::shared_ptr<bool> presenting_ = std::make_shared<bool>(false);
};

} // namespace gui
