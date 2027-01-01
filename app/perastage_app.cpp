/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#include "perastage_app.h"
#include "gdtf/standalone_editor.h"
#include "local_live_controller.h"
#include "guiconfigservices.h"
#include "osc_controller.h"
#include "build_info.h"
#include "filesystem_path_utils.h"
#include "gdtfloader.h"
#include "localization/localization_manager.h"
#include "app_version.h"
#include "configmanager.h"
#include "symbols/project_fixture_symbol_runtime.h"
#include "diagnostics/CrashHandler.h"
#include "diagnostics/DiagnosticLogger.h"
#include "mainwindow.h"
#include "platform_locale.h"
#include "projectutils.h"
#include "typography/font_resources.h"
#include "cache_service.h"
#include "apppaths.h"
#include "splashscreen.h"
#include "startup_profile.h"
#include <filesystem>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdlib>
#include <deque>
#include <chrono>
#include <memory>
#include <new>
#include <optional>
#include <utility>
#include <string>
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif
#include <wx/stackwalk.h>
#include <wx/sysopt.h>
#include <wx/uri.h>
#include <wx/weakref.h>
#include <wx/wx.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>

namespace {
#if defined(_MSC_VER) && defined(_DEBUG)
// Configures optional CRT leak checking for Windows debug builds via an environment toggle.
void ConfigureWindowsDebugHeapLeakCheck() {
  int flags = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);
  const char *requestedLeakCheck = std::getenv("PERASTAGE_CRT_LEAK_CHECK");
  const bool enableLeakCheck =
      requestedLeakCheck && std::string(requestedLeakCheck) == "1";

  if (enableLeakCheck) {
    flags |= _CRTDBG_LEAK_CHECK_DF;
  } else {
    flags &= ~_CRTDBG_LEAK_CHECK_DF;
  }

  _CrtSetDbgFlag(flags);
}
#endif
} // namespace

// Constructs application-owned services where their concrete types are complete.
MyApp::MyApp() = default;

// Destroys application-owned services where their concrete types are complete.
MyApp::~MyApp() = default;

// Initializes the application, creates the main window, and routes startup open requests.
bool MyApp::OnInit() {
  startup_metrics_ = std::make_shared<startup::Metrics>();
#if defined(_MSC_VER) && defined(_DEBUG)
  ConfigureWindowsDebugHeapLeakCheck();
#endif

  const platform::LocaleSetupResult localeSetup =
      platform::EnsureProcessTextLocale();

  const wxString launchCwdWx = wxFileName::GetCwd();
  const wxCharBuffer launchCwdUtf8Buffer = launchCwdWx.ToUTF8();
  const std::string launchWorkingDirectoryUtf8 =
      launchCwdUtf8Buffer ? std::string(launchCwdUtf8Buffer.data())
                          : launchCwdWx.ToStdString();

  launchDirectory_ = PathUtils::PathFromUtf8(launchWorkingDirectoryUtf8);
  std::vector<startup::OpenRequest> args;
  for (int i = 1; i < argc; ++i)
    if (auto request = startup::LocalOpen(argv[i], launchDirectory_)) args.push_back(*request);
  SetAppName(app::kName);
  SetVendorName("Perasoft");

  // Ensure a stable working directory when launching from Explorer.
  // This avoids issues caused by relative paths during startup/project load.
  {
    wxFileName exe(wxStandardPaths::Get().GetExecutablePath());
    if (exe.IsOk()) {
      wxFileName::SetCwd(exe.GetPath());
    }
  }

  // Enable support for common image formats used by the app
  wxInitAllImageHandlers();

  // Force dark mode when supported by the wxWidgets version in use
#if wxCHECK_VERSION(3, 3, 0)
  SetAppearance(wxApp::Appearance::Dark);
#endif

  // Enable dark mode for Windows (if supported by wxWidgets)
  wxSystemOptions::SetOption("msw.useDarkMode", 1);

  // Initialize logging and crash reporting before creating user-facing windows.
  diagnostics::DiagnosticLogger::Initialize();
  diagnostics::CrashHandler::Initialize();
  diagnostics::DiagnosticLogger::Info(
      std::string("Perastage startup: version=") +
      std::string(perastage::build_info::appVersionDisplay()) +
      " commit=" + std::string(perastage::build_info::gitCommit()) +
      " build_type=" +
      std::string(perastage::build_info::buildConfiguration()) +
      " platform=" + std::string(perastage::build_info::targetPlatform()) +
      " text_locale=" + localeSetup.activeLocale);
  if (!localeSetup.note.empty())
    diagnostics::DiagnosticLogger::Warning("Startup text locale: " + localeSetup.note);

  // Load preferences before UI localization; localization preserves LC_NUMERIC for technical data.
  const auto userConfigStartedAt = startup::Metrics::Clock::now();
  UserPreferencesStore config;
  config.LoadUserConfig();
  CacheService::Configure(CacheService::ReadLimits(config),
      [](const std::string &message) { diagnostics::DiagnosticLogger::Warning(message); });
  const std::string configuredLanguageCode =
      config.GetValue(localization::kUiLanguageConfigKey).value_or("");
  const localization::AppLanguage requestedLanguage =
      localization::ParseAppLanguageCode(configuredLanguageCode);
  const localization::LocalizationInitResult localizationResult =
      localization::LocalizationManager::Get().Initialize(requestedLanguage);
  startup_metrics_->userConfigMs =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          startup::Metrics::Clock::now() - userConfigStartedAt)
          .count();
  if (!localizationResult.diagnostic.empty() &&
      localizationResult.activeLanguage != localizationResult.requestedLanguage) {
    diagnostics::DiagnosticLogger::Warning("Startup localization: " +
                                          localizationResult.diagnostic);
  }

  typography::GetFontCatalog(ProjectUtils::GetResourceRoot());

  // Let Finder deliver initial open events before constructing either shell.
  startup_resolution_started_at_ = startup::Metrics::Clock::now();
  auto resolve = [this, args, configuredLanguageCode, localizationResult] {
    const auto plan = startup::Plan(pending_, args);
    pending_.clear();
    if (plan.NeedsProject()) StartProject(plan.project);
    startup_resolution_pending_.store(false);
    for (const auto &path : plan.definitions) gui::OpenDefinition(PathUtils::PathFromUtf8(path));
    for (const auto &late : std::exchange(pending_, {}))
      HandleExternalOpenPath(wxString::FromUTF8(late.path));
    ShowLocalizationFallbackWarningIfNeeded(configuredLanguageCode, localizationResult.activeLanguage);
  };
#ifdef __WXOSX__
  CallAfter([this, resolve] { CallAfter(resolve); });
#else
  resolve();
#endif
  return true;
}

void MyApp::StartProject(const std::optional<std::string> &path) {
  project_load_event_sent_.store(false);
  symbols::InstallProjectFixtureSymbolProvider(
      [] { return &ConfigManager::Get().GetProjectFixtureSymbols(); });
  SplashScreen::Show();
  SplashScreen::SetMessage(_("Running library bootstrap..."));
  for (const auto &root : {AppPaths::GetUserDataDir() / "library",
                          AppPaths::GetUserDataTempFallbackDir() / "library",
                          ProjectUtils::GetBaseLibraryPath("")}) {
    const auto cleanup = CacheService::CleanupLegacyViewerCaches(root);
    for (const auto &error : cleanup.errors)
      diagnostics::DiagnosticLogger::Warning(error);
  }
  ProjectUtils::RunStartupLibraryBootstrap();

  SplashScreen::SetMessage(_("Creating main window..."));
  const auto mainWindowStartedAt = startup::Metrics::Clock::now();
  MainWindow *mainWindow =
      new MainWindow(app::kName, nullptr, startup_metrics_);
  SetTopWindow(mainWindow);
  project_ = mainWindow;
  mainWindow->Bind(wxEVT_DESTROY, [this, mainWindow](wxWindowDestroyEvent &event) {
    if (event.GetEventObject() == mainWindow) StopProject();
    event.Skip();
  });
  // Never start the endpoint from a saved project or profile.
  auto &access = GetDefaultGuiConfigServices().Preferences().localAccess;
  access.Bind([this, mainWindow, &access](bool enable) {
    if (!enable) {
      // A nested GUI event must not destroy its active request handler.
      if (local_live_controller_) local_live_controller_->Stop();
      return true;
    }
    if (local_live_controller_ && !local_live_controller_->CanRestart()) return false;
    auto controller = std::make_unique<LocalLiveController>(*mainWindow, access);
    std::string error;
    if (!controller->Start(error)) {
      diagnostics::DiagnosticLogger::Warning("Local live IPC unavailable: " + error);
      return false;
    }
    local_live_controller_ = std::move(controller);
    return true;
  }, [this](const auto &file, auto grants) {
    return local_live_controller_ && local_live_controller_->Authorize(file, grants);
  });
  osc_controller_ = std::make_unique<OscController>(*mainWindow);
  std::string oscError;
  if (!osc_controller_->Start(oscError))
    diagnostics::DiagnosticLogger::Warning("OSC unavailable: " + oscError);
  startup_metrics_->mainWindowConstructionMs =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          startup::Metrics::Clock::now() - mainWindowStartedAt)
          .count();
  SplashScreen::SetMessage(_("Loading last project..."));
  const auto selected = path ? path : ProjectUtils::LoadLastProjectPath();
  const auto ref = project_;
  mainWindow->CallAfter([this, ref, path, selected]() {
    if (!ref) return;
    startup_metrics_->startupPathResolutionMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            startup::Metrics::Clock::now() - startup_resolution_started_at_).count();
    QueueProjectLoadedEvent(ref, false, path.has_value(), selected.value_or(""));
  });
}

// Shows a single user-facing warning when a configured translation falls back to English.
void MyApp::ShowLocalizationFallbackWarningIfNeeded(
    const std::string &configuredLanguageCode,
    localization::AppLanguage activeLanguage) {
  if (localization_fallback_warning_shown_ || configuredLanguageCode != "es" ||
      activeLanguage == localization::AppLanguage::Spanish) {
    return;
  }
  localization_fallback_warning_shown_ = true;
  wxMessageBox(
      _("The Spanish translation catalog is not available in this build. "
      "Perastage is using English."),
      _("Translation catalog unavailable"), wxOK | wxICON_WARNING);
}

void MyApp::MacOpenFile(const wxString &fileName) { HandleExternalOpenPath(fileName); }

void MyApp::MacOpenFiles(const wxArrayString &fileNames) {
  for (const auto &file : fileNames) MacOpenFile(file);
}

void MyApp::MacOpenURL(const wxString &url) { HandleExternalOpenPath(url); }

void MyApp::HandleExternalOpenPath(const wxString &path) {
  const auto request = startup::LocalOpen(path, launchDirectory_);
  if (!request) return;
  if (startup_resolution_pending_.load()) {
    pending_.push_back(*request);
  } else if (request->kind == startup::OpenKind::Gdtf) {
    gui::OpenDefinition(PathUtils::PathFromUtf8(request->path));
  } else if (!project_) {
    startup_resolution_pending_.store(true);
    StartProject(request->path);
    startup_resolution_pending_.store(false);
    for (const auto &late : std::exchange(pending_, {}))
      HandleExternalOpenPath(wxString::FromUTF8(late.path));
  } else {
    project_->CallAfter([ref = project_, file = request->path] {
      if (ref && ref->CanProcessExternalOpenPath()) ref->EnqueueExternalOpenPath(file);
    });
  }
}

void MyApp::StopProject() {
  symbols::InstallProjectFixtureSymbolProvider({});
  if (osc_controller_) osc_controller_->Stop();
  osc_controller_.reset();
  auto &access = GetDefaultGuiConfigServices().Preferences().localAccess;
  access.Set(false);
  access.Bind({});
  local_live_controller_.reset();
  project_ = nullptr;
}

// Releases application-level resources before process shutdown.
int MyApp::OnExit() {
  if (project_) StopProject();
  diagnostics::DiagnosticLogger::Info("Perastage shutdown started.");
  ShutdownGdtfCache();
  CacheService::Shutdown();
  diagnostics::CrashHandler::PrepareForRuntimeTeardown();
#if defined(_MSC_VER) && defined(_DEBUG)
  const char *requestedLeakCheck = std::getenv("PERASTAGE_CRT_LEAK_CHECK");
  if (project_load_event_sent_ && requestedLeakCheck && std::string(requestedLeakCheck) == "1") {
    ConfigManager::Get().Reset();
  }
#endif
  const int result = wxApp::OnExit();
  diagnostics::DiagnosticLogger::ShutdownForExit("Perastage shutdown completed.");
  return result;
}

// Queues a single startup project-loaded event to avoid duplicate startup routing.
void MyApp::QueueProjectLoadedEvent(const wxWeakRef<MainWindow> &mainWindowRef,
                                    bool loaded, bool clearLastProject,
                                    const std::string &path) {
  if (!mainWindowRef)
    return;
  bool expected = false;
  if (!project_load_event_sent_.compare_exchange_strong(expected, true))
    return;

  wxCommandEvent evt(EVT_PROJECT_LOADED);
  evt.SetInt(loaded ? 1 : 0);
  evt.SetExtraLong(clearLastProject ? 1 : 0);
  evt.SetString(wxString::FromUTF8(path));
  wxQueueEvent(mainWindowRef.get(), evt.Clone());
}

// Captures the latest event metadata to improve crash diagnostics.
int MyApp::FilterEvent(wxEvent &event) {
  const wxClassInfo *eventInfo = event.GetClassInfo();
  wxString eventClassName =
      eventInfo ? eventInfo->GetClassName() : wxT("UnknownEvent");
  wxString objectClassName = wxT("None");
  if (event.GetEventObject()) {
    const wxClassInfo *objectInfo = event.GetEventObject()->GetClassInfo();
    if (objectInfo) {
      objectClassName = objectInfo->GetClassName();
    } else {
      objectClassName = wxT("UnknownObject");
    }
  }
  last_event_summary_ =
      ("Last event: class=" + eventClassName +
       wxString::Format(" type=%d id=%d object=",
                        static_cast<int>(event.GetEventType()), event.GetId()) +
       objectClassName)
          .ToStdString();
  return -1;
}

namespace {
// Logs an exception message and an optional platform stack trace for diagnostics.
void LogExceptionWithStack(const std::exception &ex,
                           const char *contextMessage) {
  diagnostics::DiagnosticLogger::Error(std::string(contextMessage) + ex.what());

#if defined(__WXMSW__)
  class StackWalker : public wxStackWalker {
  public:
    std::string TakeStackTrace() {
      lines_.clear();
      Walk();
      return lines_;
    }

  protected:
    void OnStackFrame(const wxStackFrame &frame) override {
      lines_ += std::string(frame.GetName().ToStdString());
      lines_ += " (";
      lines_ += std::string(frame.GetFileName().ToStdString());
      lines_ += ":";
      lines_ += std::to_string(frame.GetLine());
      lines_ += ")\n";
    }

  private:
    std::string lines_;
  };

  StackWalker walker;
  std::string trace = walker.TakeStackTrace();
  if (!trace.empty()) {
    diagnostics::DiagnosticLogger::Error(std::string("Stack trace:\n") + trace);
  }
#endif
}
} // namespace

// Logs recoverable main-loop exceptions and keeps the app running when possible.
bool MyApp::OnExceptionInMainLoop() {
  try {
    throw;
  } catch (const std::exception &ex) {
    if (dynamic_cast<const std::bad_alloc *>(&ex)) {
      diagnostics::DiagnosticLogger::Error("Unhandled exception in main loop: bad allocation.");
      if (!last_event_summary_.empty()) {
        diagnostics::DiagnosticLogger::Error(last_event_summary_);
      }
      LogExceptionWithStack(ex, "Unhandled exception in main loop: ");
      diagnostics::CrashHandler::WriteExceptionReport(
          "Unhandled exception in main loop", last_event_summary_);
      return true;
    }
    if (!last_event_summary_.empty()) {
      diagnostics::DiagnosticLogger::Error(last_event_summary_);
    }
    LogExceptionWithStack(ex, "Unhandled exception in main loop: ");
    diagnostics::CrashHandler::WriteExceptionReport(
        "Unhandled exception in main loop", last_event_summary_);
    return true;
  } catch (...) {
    diagnostics::DiagnosticLogger::Error("Unhandled exception in main loop: unknown error.");
    diagnostics::CrashHandler::WriteExceptionReport(
        "Unhandled exception in main loop", last_event_summary_);
  }
  return false;
}

// Logs non-recoverable unhandled exceptions for post-mortem diagnostics.
void MyApp::OnUnhandledException() {
  try {
    throw;
  } catch (const std::exception &ex) {
    if (dynamic_cast<const std::bad_alloc *>(&ex)) {
      diagnostics::DiagnosticLogger::Error("Unhandled exception: bad allocation.");
      if (!last_event_summary_.empty()) {
        diagnostics::DiagnosticLogger::Error(last_event_summary_);
      }
      diagnostics::CrashHandler::WriteExceptionReport("Unhandled exception",
                                                      last_event_summary_);
      return;
    }
    if (!last_event_summary_.empty()) {
      diagnostics::DiagnosticLogger::Error(last_event_summary_);
    }
    LogExceptionWithStack(ex, "Unhandled exception: ");
    diagnostics::CrashHandler::WriteExceptionReport("Unhandled exception",
                                                    last_event_summary_);
  } catch (...) {
    diagnostics::DiagnosticLogger::Error("Unhandled exception: unknown error.");
    diagnostics::CrashHandler::WriteExceptionReport("Unhandled exception",
                                                      last_event_summary_);
  }
}
