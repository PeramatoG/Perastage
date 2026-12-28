#include "mcp_installation.h"
#include "filesystem_path_utils.h"
#include "json.hpp"
#include "preferencesdialog.h"
#include "update/update_check_preferences.h"
#include "preferences/updates_preferences_page.h"
#include "scene_table_columns.h"
#include "table_presentation_controls.h"
#include "table_presentation_preferences.h"
#include "columnutils.h"
#include <wx/checklst.h>
#include <wx/headerctrl.h>
#include <wx/evtloop.h>
#include <wx/timer.h>
#include <algorithm>
#include <wx/spinctrl.h>
#include "apppaths.h"
#include "cache_service.h"
#include <chrono>
#include <fstream>
#include <filesystem>
#include <wx/button.h>
#include "guiconfigservices.h"
#include "preferences/preferences_page.h"
#include "preferences/units_preferences_page.h"
#include "preferences/language_preferences_page.h"
#include "preferences/rider_import_preferences_page.h"
#include "model_detail_policy.h"
#include "focus/focus_preferences.h"
#include "localization/app_language.h"
#include "localization/localization_manager.h"
#include <wx/translation.h>
#include <cassert>
#include <cmath>
#include <map>
#include <iostream>
#include <wx/sizer.h>
#include <wx/app.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/frame.h>
#include <wx/modalhook.h>
#include <wx/msgdlg.h>
#include <wx/radiobox.h>
#include <wx/radiobut.h>
#include <wx/textctrl.h>
#include <wx/treebook.h>

extern int preferencesTestCredentialLoads;
extern int preferencesTestCredentialApplies;

const auto cacheTestDir = std::filesystem::temp_directory_path() /
    ("perastage-cache-preferences-" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
namespace AppPaths {
std::filesystem::path GetUserDataDir() { return cacheTestDir; }
}

class TestApp : public wxApp {
public:
  bool OnInit() override { return true; }
};
wxIMPLEMENT_APP_NO_MAIN(TestApp);

class Preferences : public IGuiPreferencesService {
public:
  std::map<std::string, std::string> values;
  std::map<std::string, float> floats;
  mutable int saves = 0;
  bool saveSucceeds = true;
  void SetValue(const std::string &key, const std::string &value) override {
    values[key] = value;
  }
  std::optional<std::string> GetValue(const std::string &key) const override {
    const auto it = values.find(key);
    return it == values.end() ? std::nullopt : std::optional<std::string>(it->second);
  }
  void RemoveKey(const std::string &key) override { values.erase(key); }
  bool SaveUserConfig() const override { ++saves; return saveSucceeds; }
  float GetFloat(const std::string &key) const override {
    const auto it = floats.find(key);
    return it == floats.end() ? 0.0f : it->second;
  }
  void SetFloat(const std::string &key, float value) override { floats[key] = value; }
};

class Notices : public wxModalDialogHook {
public:
  int restartNotices = 0;
  int cacheNotices = 0;
  int saveFailures = 0;
  int cacheResponse = wxID_NO;
private:
  int Enter(wxDialog *dialog) override {
    if (dynamic_cast<wxMessageDialog *>(dialog)) {
      if (dialog->GetTitle() == "Clear Cache") {
        ++cacheNotices;
        return cacheResponse;
      }
      if (dialog->GetTitle() == "Preferences") {
        ++saveFailures;
        return wxID_OK;
      }
      assert(dialog->GetTitle() == "Restart required");
      ++restartNotices;
      return wxID_OK;
    }
    return wxID_NONE;
  }
};

template <typename Control>
std::vector<Control *> FindControls(wxWindow *parent) {
  std::vector<Control *> found;
  for (wxWindow *child : parent->GetChildren()) {
    if (auto *control = dynamic_cast<Control *>(child))
      found.push_back(control);
    const auto descendants = FindControls<Control>(child);
    found.insert(found.end(), descendants.begin(), descendants.end());
  }
  return found;
}

wxCheckBox *SelectionCheck(wxWindow *page, const wxString &label) {
  const auto checks = FindControls<wxCheckBox>(page);
  const auto match = std::find_if(checks.begin(), checks.end(),
                                  [&](auto *check) { return check->GetLabel() == label; });
  assert(match != checks.end());
  return *match;
}

void DumpSizes(wxWindow *window, int depth = 0) {
  std::cerr << std::string(depth, ' ') << wxString(window->GetClassInfo()->GetClassName()).ToStdString()
            << " size=" << window->GetSize().x
            << " min=" << window->GetMinSize().x
            << " best=" << window->GetBestSize().x
            << " label=" << window->GetLabel().Left(60) << std::endl;
  for (auto *child : window->GetChildren())
    DumpSizes(child, depth + 1);
}

wxWindow *Page(wxTreebook *book, const wxString &name) {
  for (std::size_t i = 0; i < book->GetPageCount(); ++i) {
    if (book->GetPageText(i) == name) {
      book->SetSelection(i);
      wxTheApp->Yield();
      return book->GetPage(i);
    }
  }
  assert(false && "Missing preferences page");
  return nullptr;
}

void SendButton(PreferencesDialog &dialog, int id) {
  wxCommandEvent event(wxEVT_BUTTON, id);
  dialog.ProcessWindowEvent(event);
  wxTheApp->ProcessPendingEvents();
}

void Select(wxChoice *choice, int index, bool notify = false) {
  choice->SetSelection(index);
  if (notify) {
    wxCommandEvent event(wxEVT_CHOICE, choice->GetId());
    event.SetEventObject(choice);
    event.SetInt(index);
    choice->ProcessWindowEvent(event);
  }
}

void CheckTablePreferences(wxFrame &frame, Notices &notices) {
  using namespace perastage::tables;
  using namespace gui::scene_tables;
  Preferences preferences;
  const auto commit = [&](const std::function<void()> &apply) {
    apply();
    return preferences.SaveUserConfig();
  };
  auto *host = new wxPanel(&frame, wxID_ANY);
  auto *sizer = new wxBoxSizer(wxVERTICAL);
  host->SetSizer(sizer);
  auto makeTable = [&](Id id) {
    auto *table = new wxDataViewListCtrl(host, wxID_ANY);
    AppendColumns(*table, id, Labels(id), true);
    AddTablePresentationControls(*sizer, *table, id, preferences);
    sizer->Add(table, 1, wxEXPAND);
    return table;
  };
  auto *fixtures = makeTable(Id::Fixtures);
  auto *supports = makeTable(Id::Supports);
  frame.SetSize(760, 540);
  frame.Show();
  frame.Layout();
  wxTheApp->Yield();
  const auto &fixtureSchema = GetSchema(Id::Fixtures);
  const auto &supportSchema = GetSchema(Id::Supports);
  const int typeIndex = FindColumn(fixtureSchema, "fixture.type")->modelIndex;
  const int motorIndex = FindColumn(supportSchema, "hoist.motor")->modelIndex;
  const auto choose = [](wxChoice *choice, const wxString &name) {
    const auto index = choice->FindString(name);
    assert(index != wxNOT_FOUND);
    Select(choice, index, true);
  };
  {
    PreferencesDialog dialog(&frame, preferences, commit);
    dialog.Show();
    auto *page = Page(FindControls<wxTreebook>(&dialog).at(0), "Tables");
    auto *table = static_cast<wxChoice *>(wxWindow::FindWindowByName("tablePresentationTable", page));
    auto *preset = static_cast<wxChoice *>(wxWindow::FindWindowByName("tablePresentationPreset", page));
    auto *columns = static_cast<wxCheckListBox *>(wxWindow::FindWindowByName("tablePresentationColumns", page));
    auto *width = static_cast<wxSpinCtrl *>(wxWindow::FindWindowByName("tablePresentationWidth", page));
    assert(table->GetCount() == Registry().size() && columns->GetCount() == fixtureSchema.columns.size());
    assert(columns->GetString(0).StartsWith("Fixture ID"));
    assert(wxWindow::FindWindowByLabel("Save As...", page) != nullptr);
    choose(preset, "Essential");
    columns->Check(2, false);
    wxCommandEvent toggle(wxEVT_CHECKLISTBOX, columns->GetId());
    toggle.SetEventObject(columns);
    toggle.SetInt(2);
    columns->ProcessWindowEvent(toggle);
    columns->SetSelection(0);
    wxCommandEvent widthChange(wxEVT_TEXT, width->GetId());
    widthChange.SetString("203");
    width->ProcessWindowEvent(widthChange);
    choose(table, "Supports");
    choose(preset, "Essential");
    assert(!preferences.GetValue(kPresentationPreferenceKey));
    assert(!ColumnUtils::FindModelColumn(*fixtures, typeIndex)->IsHidden());
    assert(!ColumnUtils::FindModelColumn(*supports, motorIndex)->IsHidden());
    SendButton(dialog, wxID_APPLY);
    auto live = ReadTablePreferences(preferences);
    assert(live.For(fixtureSchema).working.front().width == 203);
    assert(live.For(supportSchema).activePreset == "essential");
    assert(ColumnUtils::FindModelColumn(*fixtures, typeIndex)->IsHidden());
    assert(ColumnUtils::FindModelColumn(*supports, motorIndex)->IsHidden());
    choose(preset, "All");
    preferences.saveSucceeds = false;
    SendButton(dialog, wxID_APPLY);
    assert(notices.saveFailures == 1 && dialog.IsShown());
    assert(ReadTablePreferences(preferences).tables == live.tables);
    assert(ColumnUtils::FindModelColumn(*supports, motorIndex)->IsHidden());
    dialog.Hide();
    wxTheApp->CallAfter([&] { SendButton(dialog, wxID_CANCEL); });
    assert(dialog.ShowModal() == wxID_CANCEL);
    assert(ReadTablePreferences(preferences).tables == live.tables);
  }
  preferences.saveSucceeds = true;
  auto *quick = FindControls<wxChoice>(host).front();
  choose(quick, "Patch");
  assert(ReadTablePreferences(preferences).For(fixtureSchema).activePreset == "patch");
  assert(!ColumnUtils::FindModelColumn(*fixtures, typeIndex)->IsHidden());
  assert(ColumnUtils::FindModelColumn(*supports, motorIndex)->IsHidden());
  auto original = ReadTablePreferences(preferences);
  auto edited = original;
  ApplyPreset(fixtureSchema, edited.For(fixtureSchema), "geometry");
  auto differentTable = original;
  ApplyPreset(supportSchema, differentTable.For(supportSchema), "geometry");
  assert(CommitTablePreferences(preferences, original, differentTable));
  assert(CommitTablePreferences(preferences, original, edited));
  auto merged = ReadTablePreferences(preferences);
  assert(merged.For(fixtureSchema).activePreset == "geometry");
  assert(merged.For(supportSchema).activePreset == "geometry");
  assert(!CommitTablePreferences(preferences, original, ReadPresentationSettings(
      R"({"version":1,"tables":{"fixtures":{"activePreset":"essential"}}})")));

  RefreshTablePresentationControls(host, preferences);
  for (auto *header : FindControls<wxHeaderCtrl>(fixtures)) {
    wxArrayInt order;
    for (unsigned index = 0; index < fixtures->GetColumnCount(); ++index)
      order.Add(index);
    std::swap(order[0], order[1]);
    header->SetColumnsOrder(order);
    auto *column = fixtures->GetColumn(0);
    auto *newFirst = fixtures->GetColumn(1);
    const int newFirstModel = newFirst->GetModelColumn();
    assert(fixtures->GetColumnPosition(newFirst) == 0);
    const int savesBeforeResize = preferences.saves;
    const int resizedModel = column->GetModelColumn();
    wxHeaderCtrlEvent moved(wxEVT_HEADER_END_REORDER, header->GetId());
    moved.SetEventObject(header);
    moved.SetColumn(1);
    moved.SetNewOrder(0);
    header->ProcessWindowEvent(moved);
    wxHeaderCtrlEvent resized(wxEVT_HEADER_END_RESIZE, header->GetId());
    resized.SetEventObject(header);
    resized.SetColumn(0);
    resized.SetWidth(fixtures->FromDIP(155));
    header->ProcessWindowEvent(resized);
    wxEventLoop loop;
    struct GestureWait : wxTimer {
      GestureWait(wxEventLoop &loop, const Preferences &preferences, int before)
          : loop(loop), preferences(preferences), before(before) {}
      void Notify() override {
        if (preferences.saves > before || ++attempts == 100)
          loop.Exit();
      }
      wxEventLoop &loop;
      const Preferences &preferences;
      int before;
      int attempts = 0;
    } wait(loop, preferences, savesBeforeResize);
    wait.Start(20);
    loop.Run();
    wait.Stop();
    assert(preferences.saves == savesBeforeResize + 1);
    auto native = ReadTablePreferences(preferences);
    const auto &layout = native.For(fixtureSchema).working;
    assert(FindColumn(fixtureSchema, layout[0].id)->modelIndex == newFirstModel);
    assert(fixtures->GetColumnPosition(ColumnUtils::FindModelColumn(*fixtures, newFirstModel)) == 0);
    const auto *resizedField = FindModelColumn(fixtureSchema, resizedModel);
    const auto resizedSetting = std::ranges::find(layout, resizedField->id, &ColumnSetting::id);
    assert(resizedSetting != layout.end() && resizedSetting->width == 155);
    assert(native.For(fixtureSchema).activePreset == "geometry" &&
           HasWorkingChanges(fixtureSchema, native.For(fixtureSchema)));
    break;
  }
  delete host;
  frame.Hide();
}

void CheckReminderPolicy() {
  using namespace gui::update;
  Preferences prefs;
  const auto now = std::chrono::system_clock::now();
  WriteStartupCheckMode(prefs, StartupCheckMode::ManualOnly);
  assert(!ShouldRunStartupCheckNow(prefs, now));
  WriteStartupCheckMode(prefs, StartupCheckMode::StartupRecommended);
  assert(ShouldRunStartupCheckNow(prefs, now));
  MarkStartupCheckRun(prefs, now);
  assert(!ShouldRunStartupCheckNow(prefs, now + std::chrono::hours(23)));
  assert(ShouldRunStartupCheckNow(prefs, now + std::chrono::hours(24)));
  WriteDismissedStartupReminderVersion(prefs, "1.8.0");
  assert(!ShouldShowStartupUpdateReminder(prefs, "1.8.0"));
  assert(ShouldShowStartupUpdateReminder(prefs, "1.9.0"));
}

int main(int argc, char **argv) {
  if (argc == 2 && std::string(argv[1]) == "--mcp-config") {
    std::string path;
    while (std::getline(std::cin, path)) {
      local_access::Installation installation;
      installation.command = PathUtils::PathFromUtf8(path);
      installation.dispatchMcp = path.ends_with(".AppImage") || path.ends_with("perastage-cli.exe");
      using local_access::Client;
      for (auto client : {Client::Codex, Client::Claude, Client::VSCode,
                          Client::LMStudio, Client::Generic})
        std::cout << nlohmann::json(installation.Configuration(client, PathUtils::PathFromUtf8(path + ".auth"))).dump() << '\n';
    }
    return 0;
  }
  CheckReminderPolicy();
  assert(wxEntryStart(argc, argv));
  assert(wxTheApp->CallOnInit());
  auto *frame = new wxFrame(nullptr, wxID_ANY, "Preferences regression");
  namespace focus = perastage::focus;
  int appliedEvents = 0, unitEvents = 0, focusGeometryEvents = 0;
  frame->Bind(EVT_UI_PREFERENCES_APPLIED, [&](wxCommandEvent &event) {
    ++appliedEvents;
    if (event.GetExtraLong()) ++focusGeometryEvents;
  });
  frame->Bind(EVT_UI_UNITS_CHANGED, [&](wxCommandEvent &) { ++unitEvents; });
  Notices notices;
  notices.Register();
  Preferences preferences;
  preferences.values = {
      {"rider_autopatch", "0"}, {"rider_layer_mode", "type"},
      {"ui_distance_unit_system", "metric"}, {"ui_weight_unit_system", "imperial"},
      {"ui_language", "es"}, {"app_update_startup_mode", "manual_only"},
      {"gdtf_mutation_policy", "preserve_imported"},
      {"mvr_truss_geometry_export_mode", "direct_geometry3d_for_truss_symbols"},
      {"selection_group_move_fixture", "1"}, {"selection_group_move_truss", "0"},
      {"selection_group_move_support", "1"}, {"selection_group_move_scene_object", "1"},
      {"viewport_magnet_show_anchor_references", "0"},
      {"viewer3d_invert_orbit_horizontal", "1"}, {"viewer3d_invert_orbit", "1"},
      {"viewer3d_render_style", "textured"},
      {model_detail::kDetailConfigKey, "high"}, {model_detail::kMovingProxyConfigKey, "1"}};
  for (int i = 1; i <= 6; ++i)
    for (const auto *suffix : {"height", "pos", "margin"})
      preferences.floats["rider_lx" + std::to_string(i) + "_" + suffix] = 2.5f * i;
  const bool localizedBuild = localization::SupportedAppLanguages().size() > 1;
  const int expectedRestartNotices = localizedBuild ? 1 : 0;
  const auto originalValues = preferences.values;
  const auto originalFloats = preferences.floats;
  auto commit = [&](const std::function<void()> &apply) {
    apply();
    return preferences.SaveUserConfig();
  };
  assert(CacheService::EnsureDirectories());
  const auto cachedFile = AppPaths::GetGdtfCatalogCachePath();
  std::ofstream(cachedFile) << "cache";
  {
    PreferencesDialog dialog(frame, preferences, commit);
    dialog.Show();
    wxTheApp->Yield();
    auto *book = FindControls<wxTreebook>(&dialog).at(0);
    assert(book->GetPageCount() == 17);
    assert(book->GetPageText(16) == "External Control");
    assert(!FindControls<wxCheckBox>(book->GetPage(16)).at(0)->GetValue());
    assert(book->GetPageText(0) == "General");
    assert(book->GetPageText(5) == "Import");
    assert(book->GetPageText(7) == "Viewer");
    assert(book->GetPageText(10) == "Focus Points");
    assert(book->GetPageText(11) == "Formats");
    assert(preferencesTestCredentialLoads == 0);
    auto cacheFields = FindControls<wxTextCtrl>(Page(book, "Cache"));
    assert(!cacheFields.empty() && !cacheFields[0]->IsEditable());
    auto *cachePage = Page(book, "Cache");
    auto *preset = wxDynamicCast(wxWindow::FindWindowByName("cache-limit", cachePage), wxChoice);
    auto *policy = wxDynamicCast(wxWindow::FindWindowByName("cache-policy", cachePage), wxChoice);
    assert(preset && preset->GetSelection() == 2 && policy && policy->GetSelection() == 0);
    preset->SetSelection(1);
    policy->SetSelection(2);
    auto cacheButtons = FindControls<wxButton>(cachePage);
    auto *sizeLabel = wxDynamicCast(wxWindow::FindWindowByName("cache-statistics", cachePage), wxStaticText);
    assert(sizeLabel);
    auto waitForSize = [&](const wxString &previous) {
      const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(5);
      wxEventLoop loop;
      wxTimer timer;
      timer.Bind(wxEVT_TIMER, [&](wxTimerEvent &) {
        if (sizeLabel->GetLabel() != previous || std::chrono::steady_clock::now() >= limit) {
          timer.Stop();
          loop.Exit();
        }
      });
      timer.Start(10);
      loop.Run();
      assert(sizeLabel->GetLabel() != previous);
    };
    waitForSize({});
    const auto initialCacheSize = sizeLabel->GetLabel();
    assert(cacheButtons.size() == 2);
    auto clearCache = [&] {
      wxCommandEvent event(wxEVT_BUTTON, cacheButtons[0]->GetId());
      cacheButtons[0]->ProcessWindowEvent(event);
    };
    clearCache();
    assert(notices.cacheNotices == 1 && std::filesystem::exists(cachedFile));
    notices.cacheResponse = wxID_YES;
    clearCache();
    waitForSize(initialCacheSize);
    assert(notices.cacheNotices == 2 && !std::filesystem::exists(cachedFile));
    assert(CacheService::GetStatistics().bytes == 0);
    assert(preferences.saves == 0 && preferences.values == originalValues);
    auto riderChecks = FindControls<wxCheckBox>(Page(book, "Rider Import"));
    assert(!riderChecks.at(0)->GetValue());
    auto riderRadios = FindControls<wxRadioButton>(Page(book, "Rider Import"));
    assert(riderRadios.at(1)->GetValue());
    auto riderFields = FindControls<wxTextCtrl>(Page(book, "Rider Import"));
    assert(riderFields.size() == 18);
    for (int i = 0; i < 18; ++i) {
      const auto parsed = Units::ParseDistanceToMillimeters(
          riderFields[i]->GetValue().ToStdString(), Units::DistanceUnitSystem::Metric);
      assert(parsed && std::abs(*parsed - 2500.0 * (i / 3 + 1)) < 0.01);
    }
    auto unitChoices = FindControls<wxChoice>(Page(book, "Units"));
    assert(unitChoices.at(0)->GetSelection() == 0);
    assert(unitChoices.at(1)->GetSelection() == 1);
    auto languageChoice = FindControls<wxChoice>(Page(book, "Language")).at(0);
    assert(languageChoice->GetSelection() == (localizedBuild ? 1 : 0));
    assert(languageChoice->GetCount() == (localizedBuild ? 7 : 1));
    if (localizedBuild) {
      const char *labels[] = {"English", "Español", "Français", "Deutsch", "简体中文", "Italiano", "Português do Brasil"};
      for (size_t i = 0; i < 7; ++i)
        assert(languageChoice->GetString(i) == wxString::FromUTF8(labels[i]));
    }
    auto updatesChoice = FindControls<wxChoice>(Page(book, "Updates")).at(0);
    assert(updatesChoice->GetSelection() == 1);
    const auto matching = FindControls<wxChoice>(Page(book, "GDTF"));
    assert(matching.size() == 4 && matching[0]->GetSelection() == 0);
    assert(matching[1]->GetSelection() == 1 && matching[2]->GetSelection() == 1);
    assert(preferencesTestCredentialLoads == 1);
    const auto checks = FindControls<wxCheckBox>(Page(book, "GDTF"));
    const auto review = std::find_if(checks.begin(), checks.end(), [](const auto *check) {
      return check->GetLabel() == "Preselect and apply best matches requiring review";
    });
    assert(review != checks.end() && (*review)->GetValue());
    (*review)->SetValue(false);
    matching[0]->SetSelection(2);
    Page(book, "Cache");
    Page(book, "GDTF");
    assert(preferencesTestCredentialLoads == 1 && matching[0]->GetSelection() == 2);
    assert(preferencesTestCredentialApplies == 0);
    auto mvrChoice = FindControls<wxChoice>(Page(book, "MVR Import / Export")).at(0);
    assert(mvrChoice->GetSelection() == 1);
    auto *autoCloseQueue = FindControls<wxCheckBox>(Page(book, "MVR Import / Export")).at(0);
    assert(!autoCloseQueue->GetValue());
    autoCloseQueue->SetValue(true);
    auto *movement = Page(book, "Selection & Movement");
    const auto selectionChecks = FindControls<wxCheckBox>(movement);
    assert(selectionChecks.size() == 6);
    assert(SelectionCheck(movement, "Fixtures move the containing group")->GetValue());
    assert(!SelectionCheck(movement, "Trusses move the containing group")->GetValue());
    assert(SelectionCheck(movement, "Supports move the containing group")->GetValue());
    assert(SelectionCheck(movement, "Scene Objects move the containing group")->GetValue());
    assert(!SelectionCheck(movement, "Show anchor references while moving or inserting elements")->GetValue());
    auto *invertPan = SelectionCheck(movement, "Invert vertical panning in 2D Viewer");
    assert(!invertPan->GetValue());
    auto *focusPage = Page(book, "Focus Points");
    auto focusRadios = FindControls<wxRadioBox>(focusPage);
    auto *wholeModel = FindControls<wxCheckBox>(focusPage).at(0);
    assert(focusRadios.size() == 2);
    assert(focusRadios[0]->GetSelection() == static_cast<int>(focus::Mode::Conventional));
    assert(focusRadios[1]->GetSelection() == static_cast<int>(focus::Lines::Selected));
    assert(!wholeModel->GetValue());
    auto viewerChecks = FindControls<wxCheckBox>(Page(book, "3D Viewer"));
    assert(viewerChecks.size() == 3);
    for (auto *check : viewerChecks)
      assert(check->GetValue());
    auto detailChoice = FindControls<wxChoice>(Page(book, "3D Viewer")).at(0);
    assert(detailChoice->GetSelection() == 2);
    auto renderRadios = FindControls<wxRadioButton>(Page(book, "3D Viewer"));
    assert(renderRadios.at(3)->GetValue());
    assert(preferences.values == originalValues && preferences.floats == originalFloats);
    assert(preferences.saves == 0 && appliedEvents == 0 && unitEvents == 0);

    // Edits in every page remain staged while switching/expanding categories.
    riderChecks[0]->SetValue(true);
    riderRadios[0]->SetValue(true);
    riderFields[0]->ChangeValue("4.5");
    Select(unitChoices[0], 1, true);
    Select(unitChoices[1], 0);
    Select(languageChoice, localizedBuild ? 4 : 0);
    Select(updatesChoice, 0);
    Select(mvrChoice, 0);
    for (auto *check : selectionChecks)
      check->SetValue(!check->GetValue());
    for (auto *check : viewerChecks)
      check->SetValue(false);
    Select(detailChoice, 0, true);
    assert(viewerChecks[2]->GetValue() && !viewerChecks[2]->IsEnabled());
    renderRadios[4]->SetValue(true);
    focusRadios[0]->SetSelection(static_cast<int>(focus::Mode::All));
    focusRadios[1]->SetSelection(static_cast<int>(focus::Lines::Always));
    wholeModel->SetValue(true);
    for (std::size_t i = 0; i < book->GetPageCount(); ++i)
      book->SetSelection(i);
    assert(detailChoice->GetSelection() == 0 && riderChecks[0]->GetValue());
    assert(preferences.values == originalValues && preferences.floats == originalFloats);

    // Resize all pages, including the long explanatory text and Rider grid.
    for (const auto size : {wxSize(760, 540), wxSize(1200, 850), wxSize(940, 680)}) {
      dialog.SetSize(dialog.FromDIP(size));
      for (std::size_t i = 0; i < book->GetPageCount(); ++i) {
        book->SetSelection(i);
        wxTheApp->Yield();
        if (auto *page = book->GetPage(i)) {
          assert(page->GetClientSize().x > 300);
          if (page->GetVirtualSize().x > page->GetClientSize().x) {
            DumpSizes(page);
            std::cerr << book->GetPageText(i) << ": client=" << page->GetClientSize().x
                      << " virtual=" << page->GetVirtualSize().x
                      << " minimum=" << page->GetSizer()->GetMinSize().x << std::endl;
          }
          assert(page->GetVirtualSize().x <= page->GetClientSize().x);
        }
      }
    }
    SendButton(dialog, wxID_APPLY);
    assert(dialog.IsShown());
    assert(preferences.GetValue("cache_limit_mib") == "2048");
    assert(preferences.GetValue("cache_limit_policy") == "stop");
    const auto savedLimits = CacheService::ReadLimits(preferences);
    assert(savedLimits.bytes == 2048 * CacheService::MiB && savedLimits.warnings);
    assert(savedLimits.policy == CacheService::Policy::Stop);
    assert(preferences.saves == 1 && appliedEvents == 1 && unitEvents == 1);
    assert(preferencesTestCredentialApplies == 1);
    assert(preferences.GetValue("gdtf_match_revision") == "2");
    assert(preferences.GetValue("gdtf_match_preselect") == "0");
    assert(focusGeometryEvents == 1);
    assert(preferences.GetValue(focus::kMode) == "all");
    assert(preferences.GetValue(focus::kWholeModel) == "1");
    assert(preferences.GetValue(focus::kLines) == "always");
    assert(notices.restartNotices == expectedRestartNotices);
    assert(preferences.GetValue("rider_autopatch") == "1");
    assert(preferences.GetValue("rider_layer_mode") == "position");
    // Existing Label formatting rounds to 0.01 ft (at most 1.524 mm error).
    assert(std::abs(preferences.GetFloat("rider_lx1_height") - 4.5f) < 0.001525f);
    assert(preferences.GetValue("ui_distance_unit_system") == "imperial");
    assert(preferences.GetValue("ui_weight_unit_system") == "metric");
    assert(preferences.GetValue("ui_language") == (localizedBuild ? "zh_CN" : "en"));
    assert(preferences.GetValue("app_update_startup_mode") == "startup");
    assert(preferences.GetValue("gdtf_mutation_policy") == "preserve_imported");
    assert(preferences.GetValue("mvr_truss_geometry_export_mode") == "standard");
    assert(preferences.GetValue("mvr_auto_close_gdtf_download_window") == "1");
    assert(preferences.GetValue("selection_group_move_fixture") == "0");
    assert(preferences.GetValue("selection_group_move_truss") == "1");
    assert(preferences.GetValue("selection_group_move_support") == "0");
    assert(preferences.GetValue("selection_group_move_scene_object") == "0");
    assert(preferences.GetValue("viewport_magnet_show_anchor_references") == "1");
    assert(preferences.GetValue("viewer2d_invert_pan_vertical") == "1");
    assert(preferences.GetValue("viewer3d_invert_orbit_horizontal") == "0");
    assert(preferences.GetValue("viewer3d_invert_orbit") == "0");
    assert(preferences.GetValue("viewer3d_render_style") == "wireframe");
    assert((model_detail::ReadPreferences(preferences) ==
            model_detail::Preferences{model_detail::Level::Low, true}));
    assert(preferences.GetValue(model_detail::kMovingProxyConfigKey) == "1");
    focusRadios[1]->SetSelection(static_cast<int>(focus::Lines::Never));
    SendButton(dialog, wxID_APPLY);
    assert(appliedEvents == 2 && unitEvents == 1 && notices.restartNotices == expectedRestartNotices);
    assert(focusGeometryEvents == 1 && preferences.GetValue(focus::kLines) == "never");
    const auto appliedValues = preferences.values;
    const auto appliedFloats = preferences.floats;
    Select(detailChoice, 2, true);
    assert(viewerChecks[2]->GetValue() && viewerChecks[2]->IsEnabled());
    riderFields[0]->ChangeValue("100");
    invertPan->SetValue(false);
    focusRadios[0]->SetSelection(static_cast<int>(focus::Mode::Disabled));
    Select(languageChoice, localizedBuild ? 1 : 0);
    dialog.Hide();
    wxTheApp->CallAfter([&] { SendButton(dialog, wxID_CANCEL); });
    assert(dialog.ShowModal() == wxID_CANCEL);
    assert(preferences.values == appliedValues && preferences.floats == appliedFloats);
    assert(preferences.saves == 2 && appliedEvents == 2 && unitEvents == 1);
    assert(notices.restartNotices == expectedRestartNotices);
  }
  // Cancel a fresh dialog with edits on every page before any Apply.
  const auto appliedValues = preferences.values;
  const auto appliedFloats = preferences.floats;
  {
    PreferencesDialog dialog(frame, preferences, commit);
    for (auto *choice : FindControls<wxChoice>(&dialog))
      Select(choice, (choice->GetSelection() + 1) % choice->GetCount());
    for (auto *check : FindControls<wxCheckBox>(&dialog))
      check->SetValue(!check->GetValue());
    for (auto *field : FindControls<wxTextCtrl>(&dialog))
      field->ChangeValue("99");
    wxTheApp->CallAfter([&] { SendButton(dialog, wxID_CANCEL); });
    assert(dialog.ShowModal() == wxID_CANCEL);
    assert(preferences.values == appliedValues && preferences.floats == appliedFloats);
    assert(preferences.saves == 2);
  }
  for (const auto channel : {gui::update::Channel::Store, gui::update::Channel::Unknown}) {
    Preferences shared;
    gui::update::WriteStartupCheckMode(shared, gui::update::StartupCheckMode::ManualOnly);
    gui::update::MarkStartupCheckRun(shared, std::chrono::system_clock::now());
    gui::update::WriteDismissedStartupReminderVersion(shared, "1.8.0");
    const auto saved = shared.values;
    UpdatesPreferencesPage page(frame, channel);
    page.LoadPreferences(shared);
    assert(FindControls<wxChoice>(&page).empty());
    page.ApplyPreferences(shared);
    assert(shared.values == saved && shared.saves == 0);
  }
  // Each release language survives page recreation and applies its canonical code.
  if (localizedBuild) {
    Preferences languagePreferences;
    for (const auto &option : localization::SupportedAppLanguages()) {
      languagePreferences.SetValue("ui_language", std::string(option.code));
      LanguagePreferencesPage page(frame);
      page.LoadPreferences(languagePreferences);
      assert(page.SelectedLanguage() == option.language);
      const auto *choice = FindControls<wxChoice>(&page).at(0);
      LanguagePreferencesPage changedPage(frame);
      languagePreferences.SetValue("ui_language", "en");
      changedPage.LoadPreferences(languagePreferences);
      Select(FindControls<wxChoice>(&changedPage).at(0), choice->GetSelection());
      changedPage.ApplyPreferences(languagePreferences);
      assert(languagePreferences.GetValue("ui_language") == option.code);
      LanguagePreferencesPage recreatedPage(frame);
      recreatedPage.LoadPreferences(languagePreferences);
      assert(recreatedPage.SelectedLanguage() == option.language);
    }
  }
  bool listening = false;
  preferences.localAccess.Bind([&](bool enabled) { listening = enabled; return true; });
  // OK commits pending edits and closes using the same notification path.
  {
    PreferencesDialog dialog(frame, preferences, commit);
    auto *book = FindControls<wxTreebook>(&dialog).at(0);
    auto *invertPan = SelectionCheck(Page(book, "Selection & Movement"), "Invert vertical panning in 2D Viewer");
    auto *allow = SelectionCheck(Page(book, "External Control"), "Allow local CLI/MCP access");
    assert(!allow->GetValue());
    auto *client = FindControls<wxChoice>(Page(book, "External Control")).at(0);
    assert(client->GetCount() == 5 && client->GetSelection() == 0);
    Select(client, 2);
    allow->SetValue(true);
    assert(!listening);
    assert(invertPan->GetValue());
    invertPan->SetValue(false);
    Select(FindControls<wxChoice>(Page(book, "3D Viewer")).at(0), 2);
    wxTheApp->CallAfter([&] { SendButton(dialog, wxID_OK); });
    assert(dialog.ShowModal() == wxID_OK);
    assert(preferences.GetValue("ui_mcp_client") == "vscode");
    assert(listening && preferences.localAccess.Set(false));
    assert(!listening);
    assert(preferences.saves == 3 && appliedEvents == 3 && unitEvents == 1);
    assert(preferences.GetValue("viewer2d_invert_pan_vertical") == "0");
    assert(model_detail::ReadPreferences(preferences).level == model_detail::Level::High);
  }
  // Exercise actual catalog loading and actual standard-ID Preferences buttons.
  if (localizedBuild) {
    const std::map<std::string, std::vector<wxString>> labels = {
        {"en", {"Apply", "OK", "Cancel"}},
        {"es", {wxString::FromUTF8("Aplicar"), "Aceptar", "Cancelar"}},
        {"fr", {"Appliquer", "OK", "Annuler"}},
        {"it", {"Applica", "OK", "Annulla"}},
        {"pt_BR", {"Aplicar", "OK", "Cancelar"}},
        {"de", {"Anwenden", "OK", "Abbrechen"}},
        {"zh_CN", {wxString::FromUTF8("应用"), wxString::FromUTF8("确定"),
                   wxString::FromUTF8("取消")}}};
    auto &manager = localization::LocalizationManager::Get();
    for (const auto &option : localization::SupportedAppLanguages()) {
      const auto loaded = manager.Initialize(option.language);
      assert(loaded.activeLanguage == option.language);
      assert(option.code == "en" || loaded.catalogLoaded);
      assert(!wxTranslations::Get() || !wxTranslations::Get()->IsLoaded("wxstd"));
      PreferencesDialog dialog(frame, preferences, commit);
      const auto &expected = labels.at(std::string(option.code));
      std::size_t index = 0;
      for (const int id : {wxID_APPLY, wxID_OK, wxID_CANCEL}) {
        const auto *button = dynamic_cast<wxButton *>(dialog.FindWindow(id));
        assert(button && button->GetId() == id);
        if (button->GetLabelText() != expected.at(index))
          std::cerr << option.code << " button " << id << ": "
                    << button->GetLabelText() << '\n';
        assert(button->GetLabelText() == expected.at(index++));
      }
    }
    manager.Initialize(localization::AppLanguage::English);
  }
  CheckTablePreferences(*frame, notices);
  namespace fs = std::filesystem;
  const auto folder = cacheTestDir / PathUtils::PathFromUtf8("MCP 灯");
  fs::create_directories(folder);
  auto executable = [&](fs::path file) {
#ifdef _WIN32
    file += ".exe";
#endif
    std::ofstream(folder / file).close();
#ifndef _WIN32
    fs::permissions(folder / file, fs::perms::owner_exec, fs::perm_options::add);
#endif
    return folder / file;
  };
  const auto desktop = executable("Perastage");
  assert(local_access::Detect(desktop, {}, false).Configuration(local_access::Client::Claude).empty());
  const auto adapter = executable("perastage-mcp");
  executable("perastage-cli");
  assert(local_access::Detect(desktop, {}, true).Configuration(local_access::Client::Claude).empty());
  const auto alias = folder / "Microsoft" / "WindowsApps" / "perastage-cli.exe";
  assert(local_access::Detect(desktop, {}, true).aliasMissing);
  assert(local_access::Detect(desktop, {}, true, "perastage-mcp.exe").command.empty());
  const auto store = local_access::Detect(desktop, {}, true, alias);
  assert(store.command == alias && store.dispatchMcp);
  assert(nlohmann::json::parse(store.Configuration(local_access::Client::Claude))
             ["mcpServers"]["perastage"]["args"] == nlohmann::json::array({"--mcp"}));
  assert(local_access::Detect(desktop, folder, false).command.empty());
  const auto config = [&](fs::path image) {
    return nlohmann::json::parse(local_access::Detect(desktop, image, false).Configuration(local_access::Client::Claude))
        .at("mcpServers").at("perastage");
  };
  assert(config({})["command"] == PathUtils::PathToUtf8(fs::canonical(adapter)));
  assert(config({})["args"].empty());
  const auto image = executable("App Image");
  assert(config(image)["command"] == PathUtils::PathToUtf8(image));
  assert(config(image)["args"] == nlohmann::json::array({"--mcp"}));
  std::filesystem::remove_all(cacheTestDir);
  delete frame;
  Preferences custom;
  const auto defaults = CacheService::ReadLimits(custom);
  assert(defaults.bytes == 5120 * CacheService::MiB && defaults.warnings);
  assert(defaults.policy == CacheService::Policy::Lru);
  CacheService::WriteLimits(custom, {317 * CacheService::MiB, CacheService::Policy::Fifo, false});
  const auto selected = CacheService::ReadLimits(custom);
  assert(selected.bytes == 317 * CacheService::MiB && !selected.warnings);
  assert(selected.policy == CacheService::Policy::Fifo);
  CacheService::WriteLimits(custom, {0, CacheService::Policy::Stop, true});
  assert(CacheService::ReadLimits(custom).bytes == 0);
  CacheService::Shutdown();
  wxTheApp->OnExit();
  wxEntryCleanup();
}
