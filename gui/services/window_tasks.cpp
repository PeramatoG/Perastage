// This file is part of Perastage. License: GPL-3.0-or-later.
#include "window_tasks.h"

#include "DiagnosticLogger.h"

namespace gui {
WindowTasks::WindowTasks() : timer_(this) {
  Bind(wxEVT_TIMER, &WindowTasks::OnTimer, this, timer_.GetId());
}

WindowTasks::~WindowTasks() { Shutdown(); }

void WindowTasks::Suspend() {
  tasks_.SuspendDelivery();
  timer_.Stop();
}

void WindowTasks::Resume() {
  tasks_.ResumeDelivery();
  ResumeTimer();
}

void WindowTasks::Shutdown() {
  Suspend();
  tasks_.Shutdown();
}

void WindowTasks::ResumeTimer() {
  if (!tasks_.DeliverySuspended() && !tasks_.Empty() && !timer_.IsRunning())
    timer_.Start(30);
}

void WindowTasks::OnTimer(wxTimerEvent &) {
  if (tasks_.DeliverySuspended() || *presenting_) return;
  auto complete = tasks_.TakeReady();
  if (tasks_.Empty()) timer_.Stop();
  if (!complete) return;

  // A completion can show a modal dialog and run a nested event loop.
  auto presenting = presenting_;
  *presenting = true;
  try {
    complete();
  } catch (const std::exception &error) {
    diagnostics::DiagnosticLogger::Error(error.what());
  } catch (...) {
    diagnostics::DiagnosticLogger::Error("Background task completion failed.");
  }
  *presenting = false;
}
} // namespace gui
