#include "standalone_editor.h"
#include "new_definition_dialog.h"
#include "gdtf_filename_policy.h"
#include "apppaths.h"
#include "filesystem_path_utils.h"
#include "fixture_part_navigator.h"
#include "fixture_symbol_comparison_panel.h"
#include "fixture_thumbnail_preview.h"
#include "gdtf/editor/standalone_save.h"
#include "gdtf_cancelable_task.h"
#include "gdtf_editor_panel.h"
#include "gdtf_session_panel_binding.h"
#include "inspection/gdtf_inspection.h"
#include "projectutils.h"
#include <wx/wx.h>
#include <wx/notebook.h>
#include <wx/iconbndl.h>
#include <wx/stdpaths.h>
#include <wx/weakref.h>

namespace gui {
namespace {
namespace fs = std::filesystem;
using namespace perastage::inspection;
using Field = gdtf::GdtfFieldId;
using Identity = GdtfTypeIdentityField;
using Physical = GdtfPhysicalPropertyField;
using Policy = gdtf::GdtfWritePolicy;

std::string Utf8(const wxString &text) { return text.ToStdString(wxConvUTF8); }
wxString Text(const fs::path &path) { return wxString::FromUTF8(PathUtils::PathToUtf8(path)); }
wxString Value(const std::string &value) { return value.empty() ? _("Unknown") : wxString::FromUTF8(value); }

gdtf::ProtectedRoots Roots() {
  const auto exe = PathUtils::PathFromUtf8(Utf8(wxStandardPaths::Get().GetExecutablePath()));
  return {exe.parent_path(), ProjectUtils::GetBaseLibraryPath(""), ProjectUtils::GetResourceRoot(),
          AppPaths::GetCacheRoot(),
          AppPaths::GetUserDataDir(), AppPaths::GetUserDataTempFallbackDir(), fs::temp_directory_path()};
}

fs::path Choose(wxWindow *parent) {
  wxFileDialog open(parent, _("Open GDTF..."), {}, {}, "GDTF (*.gdtf)|*.gdtf;*.GDTF|*.*|*.*",
                    wxFD_OPEN | wxFD_FILE_MUST_EXIST);
  return open.ShowModal() == wxID_OK ? PathUtils::PathFromUtf8(Utf8(open.GetPath())) : fs::path{};
}

wxTextCtrl *ReadOnly(wxWindow *parent) {
  return new wxTextCtrl(parent, wxID_ANY, {}, wxDefaultPosition, wxDefaultSize,
                        wxTE_MULTILINE | wxTE_READONLY | wxTE_WORDWRAP);
}

GdtfEditorPanelPresentation Present(const gdtf::GdtfEditSession &session) {
  GdtfEditorPanelPresentation p;
  const auto &s = session.Document().Description();
  p.metadataAvailable = session.Document().Valid();
  p.metadata = {s.manufacturer, s.description, s.createDate, {}, {}, s.revision, {}, s.dataVersion};
  if (!s.revisions.empty()) {
    const auto &last = s.revisions.back();
    p.metadata.modifiedBy = last.modifiedBy;
    p.metadata.userId = last.userId;
    p.metadata.lastModified = last.date;
  }
  const auto identity = [&](Identity field, const wxString &label) {
    const auto id = *gdtf_binding::ToFieldId(field);
    p.identityFields.push_back({field, Utf8(label), gdtf_binding::ValueText(session.CurrentValues(), id),
                                true, gdtf_binding::IsEditable(session, id)});
  };
  identity(Identity::FixtureTypeName, _("Name"));
  identity(Identity::Manufacturer, _("Manufacturer"));
  identity(Identity::ShortName, _("Short name"));
  identity(Identity::LongName, _("Long name"));
  const auto number = [&](Physical field, const wxString &label, const char *unit) {
    const auto id = *gdtf_binding::ToFieldId(field);
    const bool editable = gdtf_binding::IsEditable(session, id);
    p.physicalFields.push_back({field, Utf8(label), gdtf_binding::ValueText(session.CurrentValues(), id,
        editable ? "" : Utf8(_("Unknown"))), true, editable, unit, {}, {}, true});
  };
  number(Physical::Weight, _("Weight"), "kg");
  number(Physical::PowerConsumption, _("Power"), "W");
  return p;
}

class DefinitionFrame final : public wxFrame {
public:
  DefinitionFrame();
  static void ShowDraft(gdtf::DefinitionResult result);
  bool Load(const fs::path &path, bool published = false);
  fs::path source;
private:
  void BuildPages();
  void RefreshDocument();
  void RefreshTitle();
  void Change(Field field, std::string text);
  void Mode(const std::string &name);
  void Resources();
  void Wheel(int selection);
  bool Confirm();
  bool Save(bool copy);
  bool Dirty() const { return session && (session->RequiresApply() || !invalid.empty()); }

  GdtfInspectionResult report;
  std::optional<gdtf::GdtfEditSession> session;
  std::set<Field> invalid;
  std::string baseline;
  bool loading = false;
  bool loadedVisuals = false;
  wxNotebook *pages = nullptr;
  wxTextCtrl *summary = nullptr, *diagnostics = nullptr;
  wxPanel *overview = nullptr;
  FixtureThumbnailPreviewPanel *image = nullptr;
  FixturePartNavigator *preview = nullptr;
  wxCheckBox *toggle = nullptr;
  wxScrolledWindow *general = nullptr;
  GdtfEditorPanel *fields = nullptr, *modes = nullptr;
  FixtureSymbolComparisonPanel *symbols = nullptr;
  wxChoice *wheels = nullptr;
  GdtfWheelInspectorPanel *slots = nullptr;
  GdtfResourceBitmapCache cache;
};

DefinitionFrame::DefinitionFrame() : wxFrame(nullptr, wxID_ANY, _("GDTF Editor")) {
  const auto iconPath = ProjectUtils::ResolveResourcePath("PerastageGDTF.ico");
  if (!iconPath.empty()) {
    const wxIconBundle icons(Text(iconPath), wxBITMAP_TYPE_ICO);
    if (!icons.IsEmpty()) SetIcons(icons);
  }
  const auto area = wxGetClientDisplayRect();
  const auto desired = FromDIP(wxSize(1080, 670));
  SetSize(std::min(area.width, desired.x), std::min(area.height, desired.y));
  Centre();
  auto *bar = new wxMenuBar;
  auto *file = new wxMenu;
  file->Append(wxID_NEW, _("New GDTF...\tCtrl+N"));
  const int duplicate = file->Append(wxID_ANY, _("Duplicate as new type..."))->GetId();
  file->Append(wxID_OPEN, _("Open GDTF...\tCtrl+O"));
  file->Append(wxID_SAVE, _("Save\tCtrl+S"));
  file->Append(wxID_SAVEAS, _("Save As...\tCtrl+Shift+S"));
  const int validate = file->Append(wxID_ANY, _("GDTF validation"))->GetId();
  file->Append(wxID_REVERT, _("Reset changes"));
  file->AppendSeparator();
  file->Append(wxID_CLOSE, _("Close\tCtrl+W"));
  bar->Append(file, _("&File"));
  SetMenuBar(bar);
  CreateStatusBar();
  BuildPages();
  Bind(wxEVT_MENU, [this](wxCommandEvent &) { NewDefinition(this); }, wxID_NEW);
  Bind(wxEVT_MENU, [this](wxCommandEvent &) {
    if (!session || loading) return;
    if (Dirty()) {
      wxMessageBox(_("Save or reset changes before duplicating."), _("GDTF Editor"), wxOK, this);
      return;
    }
    auto result = gdtf::DuplicateDefinition(*session, baseline);
    if (!result.session) {
      wxMessageBox(wxString::FromUTF8(result.error), _("GDTF Editor"), wxICON_ERROR, this);
      return;
    }
    ShowDraft(std::move(result));
  }, duplicate);
  Bind(wxEVT_MENU, [this](wxCommandEvent &) {
    const auto path = Choose(this);
    if (!path.empty() && Confirm()) Load(path);
  }, wxID_OPEN);
  Bind(wxEVT_MENU, [this](wxCommandEvent &) {
    if (!session) return;
    if (!session->Context().editingAllowed) {
      pages->SetSelection(4);
      return;
    }
    const auto error = invalid.empty() ? gdtf::ValidateStandalone(*session, baseline) : Utf8(_("Invalid value"));
    wxMessageBox(error.empty() ? _("OK") : wxString::FromUTF8(error), _("GDTF validation"),
                 wxOK | (error.empty() ? wxICON_INFORMATION : wxICON_ERROR), this);
  }, validate);
  Bind(wxEVT_MENU, [this](wxCommandEvent &) { Save(false); }, wxID_SAVE);
  Bind(wxEVT_MENU, [this](wxCommandEvent &) { Save(true); }, wxID_SAVEAS);
  Bind(wxEVT_MENU, [this](wxCommandEvent &) {
    if (session) { session->Reset(); RefreshDocument(); }
  }, wxID_REVERT);
  Bind(wxEVT_MENU, [this](wxCommandEvent &) { Close(); }, wxID_CLOSE);
  Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &e) {
    if (e.CanVeto() && (loading || !Confirm())) e.Veto();
    else e.Skip();
  });
}

void DefinitionFrame::BuildPages() {
  pages = new wxNotebook(this, wxID_ANY);
  overview = new wxPanel(pages);
  auto *row = new wxBoxSizer(wxHORIZONTAL);
  auto *left = new wxBoxSizer(wxVERTICAL);
  summary = ReadOnly(overview);
  image = new FixtureThumbnailPreviewPanel(overview);
  left->Add(summary, 1, wxEXPAND);
  left->Add(image, 0, wxEXPAND | wxTOP, FromDIP(6));
  toggle = new wxCheckBox(overview, wxID_ANY, _("Preview"));
  toggle->SetValue(true);
  left->Add(toggle, 0, wxALL, FromDIP(6));
  row->Add(left, 1, wxEXPAND | wxALL, FromDIP(8));
  overview->SetSizer(row);
  toggle->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &event) {
    if (preview) {
      preview->Show(event.IsChecked());
      if (event.IsChecked()) preview->LoadFixture(PathUtils::PathToUtf8(source));
    }
    overview->Layout();
  });
  pages->AddPage(overview, _("Overview"));
  general = new wxScrolledWindow(pages);
  general->SetScrollRate(FromDIP(8), FromDIP(8));
  fields = new GdtfEditorPanel(general);
  auto *column = new wxBoxSizer(wxVERTICAL);
  column->Add(fields, 1, wxEXPAND | wxALL, FromDIP(8));
  general->SetSizer(column);
  GdtfEditorPanelConfiguration config;
  config.modes.visible = config.channelSummary.visible = false;
  for (auto &section : config.singleColumnOrder)
    if (section.section == GdtfEditorSection::Metadata) section.growProportion = 0;
  fields->Configure(config);
  fields->SetIdentityChangeCallback([this](Identity f, const auto &v) { Change(*gdtf_binding::ToFieldId(f), v); });
  fields->SetPhysicalPropertyChangeCallback([this](Physical f, const auto &v) { Change(*gdtf_binding::ToFieldId(f), v); });
  fields->SetMetadataDescriptionChangeCallback([this](const auto &v) { Change(Field::FixtureTypeDescription, v); });
  pages->AddPage(general, _("General / Physical"));
  modes = new GdtfEditorPanel(pages);
  config.metadata.visible = config.typeIdentity.visible = config.physicalProperties.visible = false;
  config.modes.visible = true;
  modes->Configure(config);
  modes->SetModeSelectionCallback([this](const auto &name) { Mode(name); });
  pages->AddPage(modes, _("Modes and channels"));
  auto *visual = new wxNotebook(pages, wxID_ANY);
  auto *wheelPage = new wxPanel(visual);
  auto *wheelLayout = new wxBoxSizer(wxVERTICAL);
  wheels = new wxChoice(wheelPage, wxID_ANY);
  slots = new GdtfWheelInspectorPanel(wheelPage);
  wheelLayout->Add(wheels, 0, wxEXPAND);
  wheelLayout->Add(slots, 1, wxEXPAND);
  wheelPage->SetSizer(wheelLayout);
  wheels->Bind(wxEVT_CHOICE, [this](wxCommandEvent &e) { Wheel(e.GetSelection()); });
  visual->AddPage(wheelPage, _("GDTF wheels"));
  symbols = new FixtureSymbolComparisonPanel(visual);
  visual->AddPage(symbols, _("Symbols"));
  pages->AddPage(visual, _("Visual resources"));
  diagnostics = ReadOnly(pages);
  pages->AddPage(diagnostics, _("Revisions / Validation"));
  pages->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, [this](wxBookCtrlEvent &e) {
    if (e.GetEventObject() == pages && e.GetSelection() == 3 && !loadedVisuals && session) Resources();
    e.Skip();
  });
}

bool DefinitionFrame::Load(const fs::path &path, bool published) {
  if (loading) return false;
  loading = true;
  GdtfInspectionResult next;
  std::string version;
  const auto read = [&](auto canceled) {
    version = gdtf::FileVersion(path);
    if (!canceled()) next = InspectGdtf(Request{path}, [&](const auto &) { return !canceled(); });
    if (version != gdtf::FileVersion(path)) version.clear();
  };
  bool done = true;
  if (published) read([] { return false; });
  else done = RunGdtfTask(this, _("Open GDTF..."), read, _("GDTF Editor"));
  loading = false;
  if (!done) return false;
  if (version.empty() || version == "absent") {
    wxMessageBox(_("File unavailable or changed on disk."), _("GDTF Editor"), wxICON_ERROR, this);
    return false;
  }
  modes->SetInspectionData(nullptr, nullptr);
  source = path;
  baseline = version;
  report = std::move(next);
  const auto policy = !report.Success() ? Policy::ReadOnly :
      gdtf::ExternalDestination(path, Roots()) ? Policy::OverwriteOwnedFile : Policy::SaveAsNewStandaloneFile;
  session.emplace(gdtf::MakeStandaloneContext(report.document ? std::move(*report.document) :
                                               gdtf::GdtfDocument{}, policy));
  RefreshDocument();
  return true;
}

void DefinitionFrame::ShowDraft(gdtf::DefinitionResult result) {
  auto *editor = new DefinitionFrame;
  editor->source = result.session->Document().SourcePath();
  editor->baseline = std::move(result.version);
  editor->report = std::move(result.inspection);
  editor->session = std::move(result.session);
  editor->Show();
  editor->RefreshDocument();
}

void DefinitionFrame::Mode(const std::string &name) {
  const auto *node = report.modeChannels ? report.modeChannels->FindMode(name) : nullptr;
  modes->SetInspectionData(node, report.wheelCatalog ? &*report.wheelCatalog : nullptr);
  modes->SetModeBrowserNodes(BuildGdtfModeBrowserPresentation(node));
  modes->SetChannels(BuildGdtfModeChannelSummaryPresentation(node));
  modes->SetChannelCount(node ? std::to_string(node->calculatedFootprint) : "");
}

void DefinitionFrame::Resources() {
  loadedVisuals = true;
  symbols->SetArchivePath(PathUtils::PathToUtf8(source));
  wheels->Clear();
  slots->ClearPresentation();
  if (report.wheelCatalog)
    for (const auto &wheel : report.wheelCatalog->wheels) wheels->Append(Value(wheel.name));
  if (wheels->IsEmpty()) wheels->Append(_("Unknown"));
  wheels->SetSelection(0);
  Wheel(0);
}

void DefinitionFrame::Wheel(int selection) {
  if (!report.wheelCatalog || selection < 0 ||
      size_t(selection) >= report.wheelCatalog->wheels.size()) return;
  const auto &wheel = report.wheelCatalog->wheels[selection];
  GdtfWheelInspectorPresentation p;
  p.activeText = wheel.name;
  for (const auto &slot : wheel.slots) {
    GdtfWheelInspectorSlotPresentation item;
    item.label = std::to_string(slot.index) + " " + slot.name;
    item.rawColor = slot.rawColor;
    item.mediaResource = slot.mediaFileName;
    item.previewStatus = slot.mediaFileName + " " + slot.rawColor;
    if (!slot.mediaFileName.empty() && p.slots.size() < 64) {
      auto data = gdtf::ReadGdtfArchiveResource(source, slot.mediaFileName, 4u * 1024u * 1024u);
      if (data.Success()) {
        auto result = cache.GetOrCreate(baseline, data.entryPath, data.bytes, FromDIP(wxSize(128, 128)),
                                        GetBackgroundColour());
        item.hasThumbnail = item.hasPreview = result.decoded;
        item.thumbnail = item.preview = result.bitmap;
      }
    }
    p.slots.push_back(std::move(item));
  }
  slots->SetPresentation(p);
}

void DefinitionFrame::RefreshDocument() {
  const auto &doc = session->Document();
  const auto &s = doc.Description();
  invalid.clear();
  loadedVisuals = false;
  cache.Clear();
  pages->ChangeSelection(0);
  fields->SetPresentation(Present(*session));
  fields->SetMetadataDescriptionEditable(session->Context().editingAllowed);
  fields->InvalidateBestSize();
  general->Layout();
  general->FitInside();
  modes->SetModes(s.dmxModeNames);
  modes->SetModeSelectionEnabled(!s.dmxModeNames.empty());
  const std::string first = s.dmxModeNames.empty() ? "" : s.dmxModeNames.front();
  modes->SetSelectedMode(first);
  Mode(first);
  wxString details;
  const bool passive = gdtf::HasEmptyModeCollection(doc);
  const auto append = [&](const auto &finding) {
    if (passive && finding.code == "gdtf.description.missing_usable_dmx_mode") return;
    details += wxString::FromUTF8(finding.message) + "\n";
  };
  for (const auto &finding : report.inspection.diagnostics) append(finding);
  for (const auto &check : report.validation)
    for (const auto &finding : check.diagnostics) append(finding);
  const wxString status = !session->Context().editingAllowed ? _("Read-only") :
      details.empty() ? _("OK") : _("Diagnostics");
  details = status + "\n" + details + "\n" + _("Revisions") + "\n";
  for (const auto &r : s.revisions)
    details += Value(r.date) + "   " + Value(r.modifiedBy) + "   " + Value(r.text) + "\n";
  details += "\n" + _("Visual resources") + "\n";
  for (const auto &entry : doc.Archive().entries) details += wxString::FromUTF8(entry.path) + "\n";
  diagnostics->ChangeValue(details);
  const auto number = [&](Field f) {
    return Value(gdtf_binding::ValueText(session->CurrentValues(), f));
  };
  wxString text = _("Revisions / Validation") + "   " + status + "\n\n" +
      Value(s.manufacturer) + "   " + Value(s.fixtureTypeName) + "\n" +
      Value(s.shortName) + "   " + Value(s.longName) + "\n\nGDTF " + Value(s.dataVersion) +
      "\nFixtureTypeID   " + Value(s.fixtureTypeId) + "\n\n" + Value(s.description) +
      "\n\n" + _("Weight") + "   " + number(Field::Weight) + " kg\n" +
      _("Power") + "   " + number(Field::PowerConsumption) + " W\n";
  if (!s.electricalPower.canCorrectInput)
    text += (s.electricalPower.consumers.empty() && s.electricalPower.properties.empty()
        ? _("No existing GDTF input to correct") : _("Check wiring, references and conflicting inputs")) + "\n";
  text += "\n" + _("Modes and channels") + "\n";
  if (first.empty()) text += (passive ? _("No DMX channels") : _("Unknown")) + "\n";
  modes->Enable(!first.empty());
  if (report.modeChannels)
    for (const auto &mode : report.modeChannels->modes)
      text += Value(mode.name) + wxString::Format("    %d\n", mode.calculatedFootprint);
  summary->ChangeValue(text);
  RefreshTitle();
  if (!doc.Valid()) pages->ChangeSelection(4);
  overview->Enable(doc.Valid());
  pages->GetPage(3)->Enable(doc.Valid());
  const auto path = doc.Valid() ? PathUtils::PathToUtf8(source) : "";
  image->SetArchivePath(path);
  if (!preview && doc.Valid()) {
    preview = new FixturePartNavigator(overview);
    overview->GetSizer()->Add(preview, 1, wxEXPAND | wxALL, FromDIP(8));
  }
  overview->Layout();
  if (preview) {
    preview->Show(doc.Valid() && toggle->IsChecked());
    if (preview->IsShown()) preview->LoadFixture(path);
  }
}

void DefinitionFrame::Change(Field field, std::string text) {
  if (!session) return;
  if (field == Field::PowerConsumption || field == Field::Weight)
    std::replace(text.begin(), text.end(), ',', '.');
  if (session->SetValue(field, text)) invalid.erase(field);
  else invalid.insert(field);
  RefreshTitle();
}

void DefinitionFrame::RefreshTitle() {
  const bool writable = session->Context().editingAllowed;
  const bool draft = bool(session->Context().creation);
  wxString state;
  if (!invalid.empty() || !session->Validate().empty()) state = _("Invalid value");
  else if (draft) state = _("Unsaved");
  else if (!writable) state = _("Read-only");
  else if (session->Context().writePolicy != Policy::OverwriteOwnedFile) state = _("Save As...");
  const auto title = (draft ? Value(session->Document().Description().fixtureTypeName) :
                              Text(source.filename())) + wxString(L" \u2014 ") + _("GDTF Editor");
  const wxString marker = Dirty() ? "* " : "";
  SetTitle(marker + title + "   " + state);
  SetStatusText(draft ? state : state + "   " + Text(source));
  GetMenuBar()->Enable(wxID_SAVE, writable && Dirty());
  GetMenuBar()->Enable(wxID_SAVEAS, writable);
  GetMenuBar()->Enable(wxID_REVERT, session->IsDirty() || !invalid.empty());
}

bool DefinitionFrame::Confirm() {
  if (!Dirty()) return true;
  wxMessageDialog dialog(this, _("Save changes?"), _("GDTF Editor"), wxYES_NO | wxCANCEL | wxICON_QUESTION);
  dialog.SetYesNoLabels(_("Save"), _("Discard"));
  const int result = dialog.ShowModal();
  return result == wxID_NO || (result == wxID_YES && Save(false));
}

bool DefinitionFrame::Save(bool copy) {
  if (!session || loading || !session->Context().editingAllowed) return false;
  const auto errors = session->Validate();
  if (!invalid.empty() || !errors.empty()) {
    wxMessageBox(errors.empty() ? _("Invalid value") : wxString::FromUTF8(errors.front().message),
                 _("GDTF Editor"), wxICON_ERROR, this);
    return false;
  }
  if (!copy && !Dirty()) return true;
  auto path = source;
  const bool external = session->Context().writePolicy == Policy::OverwriteOwnedFile;
  if (copy || !external) {
    const auto filename = session->Context().creation ?
        wxString::FromUTF8(gdtf_filename_policy::BuildCanonicalFileName(
            gdtf_binding::ValueText(session->CurrentValues(), Field::Manufacturer),
            gdtf_binding::ValueText(session->CurrentValues(), Field::FixtureTypeName))) : Text(source.filename());
    wxFileDialog save(this, _("Save As..."), external ? Text(source.parent_path()) :
        wxStandardPaths::Get().GetDocumentsDir(), filename, "GDTF (*.gdtf)|*.gdtf", wxFD_SAVE);
    if (save.ShowModal() != wxID_OK) return false;
    path = PathUtils::PathFromUtf8(Utf8(save.GetPath()));
    if (!path.has_extension()) path += ".gdtf";
  }
  gdtf::StandaloneSave request{path, baseline, gdtf::FileVersion(path), Roots()};
  if (request.confirmedVersion != "absent") {
    wxMessageDialog confirm(this, _("Replace existing file?") + "\n" + Text(path),
                            _("GDTF Editor"), wxYES_NO | wxCANCEL | wxICON_WARNING);
    confirm.SetYesNoLabels(_("Save with backup"), _("Save"));
    const int choice = confirm.ShowModal();
    if (choice != wxID_YES && choice != wxID_NO) return false;
    request.backup = choice == wxID_YES;
  }
  wxBusyCursor busy;
  const auto error = gdtf::PublishStandalone(*session, request);
  if (!error.empty()) {
    wxMessageBox(wxString::FromUTF8(error), _("GDTF Editor"), wxICON_ERROR, this);
    return false;
  }
  return Load(path, true);
}
} // namespace

void OpenDefinition(const fs::path &path) {
  for (auto *window : wxTopLevelWindows) {
    auto *frame = dynamic_cast<DefinitionFrame *>(window);
    std::error_code ec;
    if (frame && !frame->IsBeingDeleted() && fs::equivalent(frame->source, path, ec)) {
      frame->Iconize(false);
      frame->Raise();
      return;
    }
  }
  auto *editor = new DefinitionFrame;
  editor->source = path;
  editor->Show();
  editor->CallAfter([editor, path] {
    if (!editor->IsBeingDeleted() && !editor->Load(path)) editor->Destroy();
  });
}

void NewDefinition(wxWindow *parent) {
  auto result = PromptForDefinition(parent);
  if (result.session) DefinitionFrame::ShowDraft(std::move(result));
}

void ChooseDefinition(wxWindow *parent) {
  const auto path = Choose(parent);
  if (!path.empty()) OpenDefinition(path);
}
} // namespace gui
