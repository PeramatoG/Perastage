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
#include "scene_navigator_actions.h"
#include "fixtureeditdialog.h"
#include "gdtf/fixture_symbol_comparison_panel.h"
#include "configmanager.h"
#include "filesystem_path_utils.h"
#include "gdtf/fixture_part_navigator.h"
#include "fixture_gdtf_apply_services.h"
#include "fixturetable/fixture_table_columns.h"
#include "fixturetablepanel.h"
#include "fixtures/fixture_gdtf_resolution.h"
#include "gdtf/gdtf_color_cie.h"
#include "gdtf/fixture_instance_fields.h"
#include "scene_view_refresh.h"
#include "gdtf/gdtf_editor_panel.h"
#include "gdtf/gdtf_wheel_inspector_panel.h"
#include "gdtf/gdtf_mode_browser_presenter.h"
#include "gdtf_archive_reader.h"
#include "gdtf/gdtf_editor_layout_preferences.h"
#include "gdtf/gdtf_editor_visual_metrics.h"
#include "gdtf_source_fingerprint.h"
#include "gdtf/gdtf_session_panel_binding.h"
#include "gdtf_metadata_summary.h"
#include "gdtf/editor/gdtf_document.h"
#include "gdtf/editor/project_fixture_gdtf_apply_adapter.h"
#include "gdtf/editor/project_fixture_gdtf_context.h"
#include "gdtfdictionary.h"
#include "gdtfloader.h"
#include "guiconfigservices.h"
#include "hoist_load_recalculation_prompt.h"
#include "projectutils.h"
#include "symbolcache.h"
#include "symbols/project_fixture_symbol_runtime.h"
#include "units/units.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <sstream>
#include <set>
#include "gdtf/fixture_thumbnail_preview.h"
#include <unordered_map>
#include <unordered_set>
#include <wx/datetime.h>
#include <wx/dcbuffer.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/mstream.h>
#include <wx/notebook.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/splitter.h>
#include <wx/statbox.h>
#include <wx/wfstream.h>
#include <wx/statline.h>
#include <wx/zipstrm.h>

namespace {

// Checks whether a path resolves inside a candidate parent directory.
bool IsPathInsideDirectory(const std::filesystem::path &path,
                           const std::filesystem::path &directory) {
  if (path.empty() || directory.empty())
    return false;

  std::error_code ec;
  const std::filesystem::path canonicalPath =
      std::filesystem::weakly_canonical(path, ec);
  if (ec)
    return false;
  ec.clear();
  const std::filesystem::path canonicalDirectory =
      std::filesystem::weakly_canonical(directory, ec);
  if (ec)
    return false;

  auto pathIt = canonicalPath.begin();
  auto dirIt = canonicalDirectory.begin();
  for (; dirIt != canonicalDirectory.end(); ++dirIt, ++pathIt) {
    if (pathIt == canonicalPath.end() || *pathIt != *dirIt)
      return false;
  }
  return true;
}

// Checks whether a GDTF path belongs to the writable user fixture library.
bool IsUserFixtureLibraryPath(const std::string &path) {
  const std::filesystem::path candidate = PathUtils::PathFromUtf8(path);
  return IsPathInsideDirectory(
      candidate, PathUtils::PathFromUtf8(
                     ProjectUtils::GetWritableLibraryPath("fixtures")));
}

// Checks whether a path points to an existing regular file without throwing.
bool IsExistingRegularFile(const std::filesystem::path &path) {
  if (path.empty())
    return false;
  std::error_code ec;
  return std::filesystem::exists(path, ec) && !ec &&
         std::filesystem::is_regular_file(path, ec) && !ec;
}

// Converts a wx path string to a filesystem path for operational I/O.
std::filesystem::path PathFromWxString(const wxString &path) {
  return PathUtils::PathFromUtf8(std::string(path.ToUTF8()));
}

} // namespace

// Destroys the host-owned GDTF edit session after the dialog closes.
FixtureEditDialog::~FixtureEditDialog() = default;

// Builds the host-owned GDTF edit session from current fixture row state.
void FixtureEditDialog::BuildEditSession() {
  if (!panel || row < 0 || static_cast<size_t>(row) >= panel->rowUuids.size())
    return;
  const auto &scene =
      GetDefaultGuiConfigServices().LegacyConfigManager().GetScene();
  auto it = scene.fixtures.find(panel->rowUuids[static_cast<size_t>(row)]);
  if (it == scene.fixtures.end())
    return;
  const Fixture &fixture = it->second;

  std::filesystem::path resolvedPath;
  if (static_cast<size_t>(row) < panel->gdtfPaths.size()) {
    const auto rowPath = PathFromWxString(panel->gdtfPaths[static_cast<size_t>(row)]);
    if (IsExistingRegularFile(rowPath))
      resolvedPath = rowPath;
  }

  gui::fixtures::FixtureGdtfResolution resolution;
  std::string resolutionError;
  if (resolvedPath.empty() &&
      gui::fixtures::ResolveFixtureGdtfDeterministic(
          fixture, scene, resolution, resolutionError,
          "FixtureEditDialog::BuildEditSession")) {
    resolvedPath = PathUtils::PathFromUtf8(resolution.selectedPath);
  }
  if (resolvedPath.empty() && !resolutionError.empty())
    wxLogWarning("%s", resolutionError.c_str());

  gdtf::ProjectFixtureGdtfContextInput input;
  input.fixture = fixture;
  input.resolvedGdtfPath = resolvedPath;
  input.editorSourceFileReference =
      !resolvedPath.empty() ? PathUtils::PathToUtf8(resolvedPath) : fixture.gdtfSpec;
  if (IsExistingRegularFile(input.resolvedGdtfPath))
    input.document = gdtf::LoadGdtfDocument(input.resolvedGdtfPath);
  input.sourceKind =
      IsUserFixtureLibraryPath(PathUtils::PathToUtf8(input.resolvedGdtfPath))
          ? gdtf::GdtfSourceKind::PerastageFixtureLibraryFile
          : gdtf::GdtfSourceKind::Unknown;
  input.writePolicy = gdtf::GdtfWritePolicy::CreateDerivativeBeforeMutation;
  gdtfEditSession = std::make_unique<gdtf::GdtfEditSession>(
      gdtf::BuildProjectFixtureGdtfEditSession(input));
  sourceFingerprint = gui::BuildGdtfSourceFingerprint(resolvedPath);
}

// Returns the active resolved GDTF path used for all Fixture Edit file I/O.
std::filesystem::path FixtureEditDialog::GetActiveResolvedGdtfPath() const {
  if (gdtfEditSession) {
    const auto &path = gdtfEditSession->Context().sourcePath;
    if (IsExistingRegularFile(path))
      return path;
  }
  if (IsExistingRegularFile(pendingSelectedGdtfPath))
    return pendingSelectedGdtfPath;
  if (panel && row >= 0 && static_cast<size_t>(row) < panel->gdtfPaths.size()) {
    const auto rowPath = PathFromWxString(panel->gdtfPaths[static_cast<size_t>(row)]);
    if (IsExistingRegularFile(rowPath))
      return rowPath;
  }
  if (!panel || row < 0 || static_cast<size_t>(row) >= panel->rowUuids.size())
    return {};
  const auto &scene =
      GetDefaultGuiConfigServices().LegacyConfigManager().GetScene();
  auto it = scene.fixtures.find(panel->rowUuids[static_cast<size_t>(row)]);
  if (it == scene.fixtures.end())
    return {};
  gui::fixtures::FixtureGdtfResolution resolution;
  std::string resolutionError;
  if (gui::fixtures::ResolveFixtureGdtfDeterministic(
          it->second, scene, resolution, resolutionError,
          "FixtureEditDialog::GetActiveResolvedGdtfPath"))
    return PathUtils::PathFromUtf8(resolution.selectedPath);
  if (!resolutionError.empty())
    wxLogWarning("%s", resolutionError.c_str());
  return {};
}

// Builds the fixture editing dialog and arranges fixture, GDTF, and preview panels.
FixtureEditDialog::FixtureEditDialog(FixtureTablePanel *p, int r)
    : wxDialog(p, wxID_ANY, _("Edit Fixture"), wxDefaultPosition,
               wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX),
      panel(p), row(r) {
  if (panel && row >= 0 && static_cast<std::size_t>(row) < panel->rowUuids.size())
    targetUuid = panel->rowUuids[row];
  const auto &config = GetDefaultGuiConfigServices().LegacyConfigManager();
  sceneEpoch = config.GetSceneEpoch();
  sceneRevision = config.GetRenderRevision();
  BuildEditSession();
  wxBoxSizer *topSizer = new wxBoxSizer(wxVERTICAL);
  auto *contentPanel = new wxPanel(this, wxID_ANY);
  auto *contentSizer = new wxBoxSizer(wxVERTICAL);
  contentPanel->SetSizer(contentSizer);
  contextSplitter = new wxSplitterWindow(contentPanel, wxID_ANY, wxDefaultPosition,
                                         wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3DSASH);
  auto *fixtureScroll = new wxScrolledWindow(contextSplitter, wxID_ANY);
  fixtureScroll->SetScrollRate(0, gui::gdtf_layout::Dip(this, 12));
  auto *fixtureSpecificSizer = new wxBoxSizer(wxVERTICAL);
  fixtureScroll->SetSizer(fixtureSpecificSizer);
  auto *fixtureTitle = new wxStaticText(fixtureScroll, wxID_ANY, _("Fixture instance"));
  wxFont fixtureTitleFont = fixtureTitle->GetFont();
  fixtureTitleFont.SetWeight(wxFONTWEIGHT_BOLD);
  fixtureTitle->SetFont(fixtureTitleFont);
  fixtureSpecificSizer->Add(fixtureTitle, 0, wxEXPAND | wxBOTTOM, gui::gdtf_layout::SectionPadding(this));
  wxFlexGridSizer *fixtureGrid = new wxFlexGridSizer(2, gui::gdtf_layout::CompactFieldGap(this), gui::gdtf_layout::CompactLabelGap(this));
  fixtureGrid->AddGrowableCol(1, 1);
  instance = std::make_unique<gui::FixtureInstanceFields>(
      fixtureScroll, fixtureGrid, config.GetScene(), config.GetScene().fixtures.at(targetUuid),
      panel->columnLabels, *panel->table, row);
  SetupAssignment(fixtureScroll, fixtureGrid);

  auto *workspacePanel = new wxPanel(contextSplitter, wxID_ANY);
  auto *workspaceSizer = new wxBoxSizer(wxVERTICAL);
  workspacePanel->SetSizer(workspaceSizer);
  visualSplitter = new wxSplitterWindow(workspacePanel, wxID_ANY, wxDefaultPosition,
                                        wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3DSASH);
  auto *gdtfPanelHost = new wxPanel(visualSplitter, wxID_ANY);
  auto *gdtfHostSizer = new wxBoxSizer(wxVERTICAL);
  gdtfPanelHost->SetSizer(gdtfHostSizer);
  scope = new wxStaticText(gdtfPanelHost, wxID_ANY, "", wxDefaultPosition,
                           wxDefaultSize, wxST_ELLIPSIZE_MIDDLE);
  scope->SetFont(fixtureTitleFont);
  variant = new wxCheckBox(gdtfPanelHost, wxID_ANY, _("Create variant for this fixture only"));
  gdtfHostSizer->Add(scope, 0, wxEXPAND | wxALL, FromDIP(4));
  gdtfHostSizer->Add(variant, 0, wxLEFT, FromDIP(4));
  electrical = new wxStaticText(gdtfPanelHost, wxID_ANY, "", wxDefaultPosition,
                                wxDefaultSize, wxST_ELLIPSIZE_END);
  gdtfHostSizer->Add(electrical, 0, wxEXPAND | wxALL, FromDIP(4));
  gdtfEditorPanel = new GdtfEditorPanel(gdtfPanelHost);
  GdtfEditorPanelConfiguration gdtfConfiguration;
  gdtfConfiguration.layout = GdtfEditorPanelLayout::TwoPane;
  gdtfConfiguration.twoPaneInitialRatio = 0.45;
  gdtfConfiguration.twoPaneOrder = {
      {GdtfEditorPane::Overview, GdtfEditorSection::TypeIdentity, 0},
      {GdtfEditorPane::Overview, GdtfEditorSection::Metadata, 1},
      {GdtfEditorPane::Overview, GdtfEditorSection::PhysicalProperties, 0},
      {GdtfEditorPane::Workspace, GdtfEditorSection::Modes, 1}};
  gdtfConfiguration.metadata.title = "GDTF metadata";
  gdtfConfiguration.typeIdentity.visible = false;
  gdtfConfiguration.physicalProperties.title = "Physical properties";
  gdtfConfiguration.channelSummary.visible = false;
  gdtfConfiguration.channelSummary.title = "Mode channels";
  gdtfConfiguration.modes.title = "Modes and channels";
  gdtfEditorPanel->Configure(gdtfConfiguration);
  RefreshDefinition();
  gdtfEditorPanel->SetPhysicalPropertyChangeCallback(
      [this](GdtfPhysicalPropertyField field, const std::string &value) {
        if (auto fieldId = gui::gdtf_binding::ToFieldId(field))
          SetSessionValue(*fieldId, value);
      });
  gdtfEditorPanel->SetMetadataDescriptionChangeCallback(
      [this](const std::string &value) {
        SetSessionValue(gdtf::GdtfFieldId::FixtureTypeDescription, value);
      });
  gdtfEditorPanel->SetModeSelectionCallback([this](const std::string &) {
    UpdateChannels(false);
  });
  gdtfEditorPanel->SetWheelInspectionCallback([this](const GdtfWheelInspectorPresentation &presentation) {
    if (gdtfWheelInspectorPanel)
      gdtfWheelInspectorPanel->SetPresentation(BuildWheelInspectorVisualPresentation(presentation));
  });

  fixtureSpecificSizer->Add(fixtureGrid, 0, wxEXPAND | wxALL, gui::gdtf_layout::SectionPadding(this));
  fixtureScroll->SetMinSize(wxSize(gui::gdtf_layout::MinimumContextPaneWidth(this), -1));

  gdtfHostSizer->Add(gdtfEditorPanel, 1, wxEXPAND | wxALL, gui::gdtf_layout::SectionPadding(this));

  auto *visualPanel = new wxPanel(visualSplitter, wxID_ANY);
  auto *visualSizer = new wxBoxSizer(wxVERTICAL);
  visualPanel->SetSizer(visualSizer);
  visualNotebook = new wxNotebook(visualPanel, wxID_ANY);
  auto *previewPage = new wxPanel(visualNotebook, wxID_ANY);
  auto *previewSizer = new wxBoxSizer(wxVERTICAL);
  previewPage->SetSizer(previewSizer);
  preview = new FixturePartNavigator(previewPage);
  preview->SetMinSize(wxSize(gui::gdtf_layout::MinimumVisualPaneWidth(this),
                             gui::gdtf_layout::MinimumPreviewHeight(this)));
  previewSizer->Add(preview, 2, wxEXPAND | wxALL, gui::gdtf_layout::SectionPadding(this));
  previewSizer->Add(new wxStaticLine(previewPage), 0, wxEXPAND | wxLEFT | wxRIGHT,
                    gui::gdtf_layout::SectionPadding(this));
  fixtureThumbnailPreview = new FixtureThumbnailPreviewPanel(previewPage);
  previewSizer->Add(fixtureThumbnailPreview, 1, wxALIGN_CENTER | wxALL,
                    gui::gdtf_layout::SectionPadding(this));
  visualNotebook->AddPage(previewPage, _("Preview"));

  gdtfWheelInspectorPanel = new GdtfWheelInspectorPanel(visualNotebook);
  visualNotebook->AddPage(gdtfWheelInspectorPanel, _("GDTF wheels"));

  auto *symbolPage = new wxPanel(visualNotebook, wxID_ANY);
  wxBoxSizer *symbolRootSizer = new wxBoxSizer(wxVERTICAL);
  symbolPage->SetSizer(symbolRootSizer);
  symbolComparison = new FixtureSymbolComparisonPanel(symbolPage);
  symbolRootSizer->Add(symbolComparison, 1, wxEXPAND);
  visualNotebook->AddPage(symbolPage, _("Symbols"));

  visualSizer->Add(visualNotebook, 1, wxEXPAND);
  visualPanel->SetMinSize(wxSize(gui::gdtf_layout::MinimumVisualPaneWidth(this), -1));

  visualSplitter->SplitVertically(gdtfPanelHost, visualPanel);
  visualSplitter->SetMinimumPaneSize(gui::gdtf_layout::MinimumVisualPaneWidth(this));
  workspaceSizer->Add(visualSplitter, 1, wxEXPAND);
  contextSplitter->SplitVertically(fixtureScroll, workspacePanel);
  contextSplitter->SetMinimumPaneSize(gui::gdtf_layout::MinimumContextPaneWidth(this));
  contentSizer->Add(contextSplitter, 1, wxEXPAND);
  topSizer->Add(contentPanel, 1, wxEXPAND | wxALL, gui::gdtf_layout::OuterMargin(this));

  wxStdDialogButtonSizer *btns = new wxStdDialogButtonSizer();
  btns->AddButton(new wxButton(this, wxID_APPLY));
  btns->AddButton(new wxButton(this, wxID_OK));
  btns->AddButton(new wxButton(this, wxID_CANCEL));
  btns->Realize();
  topSizer->Add(btns, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, gui::gdtf_layout::ButtonRowMargin(this));

  Bind(wxEVT_BUTTON, &FixtureEditDialog::OnApply, this, wxID_APPLY);
  Bind(wxEVT_BUTTON, &FixtureEditDialog::OnOk, this, wxID_OK);
  Bind(wxEVT_BUTTON, &FixtureEditDialog::OnCancel, this, wxID_CANCEL);
  Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &event) {
    SaveLayoutPreferences();
    event.Skip();
  });

  SetSizer(topSizer);
  RestoreLayoutPreferences();
  SetMinSize(gui::gdtf_layout::ClampDialogSize(this, wxSize(1100, 700), wxSize(1100, 700), wxSize(1, 1)));
  UpdateChannels(false);
  UpdateVisualizers();
  UpdateMetadataSummary();
}

void FixtureEditDialog::SetupAssignment(wxWindow *host, wxFlexGridSizer *grid) {
  instance->Label(_("Type"));
  type = new wxTextCtrl(host, wxID_ANY);
  grid->Add(type, 1, wxEXPAND);
  type->Bind(wxEVT_TEXT, [this](wxCommandEvent &) {
    SetSessionValue(gdtf::GdtfFieldId::FixtureTypeName, type->GetValue().ToStdString(wxConvUTF8));
  });
  instance->Label(_("Model file"));
  auto *line = new wxBoxSizer(wxHORIZONTAL);
  source = new wxTextCtrl(host, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
  auto *browse = new wxButton(host, wxID_ANY, _("..."), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
  browse->Bind(wxEVT_BUTTON, &FixtureEditDialog::OnBrowse, this);
  line->Add(source, 1, wxEXPAND);
  line->Add(browse);
  grid->Add(line, 1, wxEXPAND);
  instance->Label(_("Mode"));
  assignedMode = new wxChoice(host, wxID_ANY);
  grid->Add(assignedMode, 1, wxEXPAND);
  assignedMode->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) {
    const auto mode = assignedMode->GetStringSelection().ToStdString(wxConvUTF8);
    SetSessionValue(gdtf::GdtfFieldId::ModeName, mode);
    gdtfEditorPanel->SetSelectedMode(mode);
    UpdateChannels();
  });
}

void FixtureEditDialog::RefreshDefinition() {
  using Field = gdtf::GdtfFieldId;
  const auto &scene = GetDefaultGuiConfigServices().LegacyConfigManager().GetScene();
  const auto &values = gdtfEditSession->CurrentValues();
  const auto path = GetActiveResolvedGdtfPath();
  const auto modes = path.empty() ? std::vector<std::string>{} : GetGdtfModes(PathUtils::PathToUtf8(path));
  const auto mode = values.modeName.value_or("");
  assignedMode->Clear();
  for (const auto &name : modes) assignedMode->Append(wxString::FromUTF8(name));
  if (!assignedMode->SetStringSelection(wxString::FromUTF8(mode)) && !mode.empty())
    assignedMode->SetSelection(assignedMode->Append(wxString::FromUTF8(mode)));
  type->ChangeValue(wxString::FromUTF8(values.fixtureTypeName.value_or("")));
  source->ChangeValue(wxString::FromUTF8(values.sourceFileReference.value_or("")));
  source->SetToolTip(source->GetValue());
  const bool pending = gdtfEditSession->IsFieldDirty(Field::SourceFileReference);
  const auto plan = gdtf::ProjectFixtureGdtfApplyAdapter::Plan(
      {gdtfEditSession->BuildApplyRequest(), &scene.fixtures, PathUtils::PathFromUtf8(scene.basePath)});
  const bool editable = !pending && plan.error.empty() && gdtfEditSession->Document().Valid();
  // Narrow UTF-8 punctuation is otherwise decoded using the Windows locale.
  const wxString separator(L" \u2014 ");
  const wxString bullet(L"  \u00B7  ");
  wxString title = _("GDTF definition") + separator + wxString::FromUTF8(PathUtils::PathToUtf8(path.filename()));
  title += separator + (pending ? _("Apply the source change first") :
      editable ? wxString::Format(_("Shared by %d fixtures"), static_cast<int>(plan.users.size())) :
                 _("Unresolved resource"));
  auto display = values;
  if (pending) {
    const auto &description = gdtfEditSession->Document().Description();
    display.powerConsumptionW = description.electricalPower.planningW;
    display.weightKg = description.weightKg;
  }
  const auto &power = gdtfEditSession->Document().Description().electricalPower;
  const bool writable = editable && power.canCorrectInput;
  const auto watts = [](std::optional<float> value) -> wxString {
    if (!value) return _("Unknown");
    gdtf::GdtfEditableValues numbers;
    numbers.powerConsumptionW = value;
    return wxString::FromUTF8(gui::gdtf_binding::ValueText(numbers, Field::PowerConsumption)) + " W";
  };
  wxString info = _("Unknown");
  if (power.source == gdtf::PlanningPowerSource::WiringConsumer ||
      (writable && !power.consumers.empty()))
    info = "WiringObject / ElectricalPayLoad";
  else if (power.source == gdtf::PlanningPowerSource::Properties ||
           (writable && !power.properties.empty()))
    info = "Properties / PowerConsumption";
  if (power.beamTotalW) info += bullet + _("Emitter total") + " " + watts(power.beamTotalW);
  if (!power.canCorrectInput) {
    info += bullet + (power.consumers.empty() && power.properties.empty()
        ? _("No existing GDTF input to correct") : _("Check wiring, references and conflicting inputs"));
  }
  wxString details = info;
  for (const auto &finding : power.diagnostics)
    details += "\n" + wxString::FromUTF8(finding.message);
  if (!power.diagnostics.empty()) info += bullet + _("Diagnostics");
  electrical->SetLabelText(info);
  electrical->SetToolTip(details);
  scope->SetLabelText(title);
  scope->SetToolTip(title);
  variant->SetValue(false);
  variant->Enable(editable);
  gdtfEditorPanel->SetMetadataDescriptionEditable(editable);
  gdtfEditorPanel->SetPresentation({false, {}, {}, {
      {GdtfPhysicalPropertyField::PowerConsumption, _("Power").ToStdString(wxConvUTF8),
       gui::gdtf_binding::ValueText(display, Field::PowerConsumption, _("Unknown").ToStdString(wxConvUTF8)),
       true, writable, "W", details.ToStdString(wxConvUTF8)},
      {GdtfPhysicalPropertyField::Weight, _("Weight").ToStdString(wxConvUTF8),
       gui::gdtf_binding::ValueText(display, Field::Weight, ""), true, editable, "kg"}},
      {modes, mode, {}, {}}});
}

// Clears session validation tooltips from the GDTF editor presentation.
void FixtureEditDialog::ClearSessionValidation() {
  if (!gdtfEditorPanel)
    return;
  gdtfEditorPanel->SetIdentityFieldValidation(
      GdtfTypeIdentityField::FixtureTypeName, {});
  gdtfEditorPanel->SetPhysicalPropertyValidation(
      GdtfPhysicalPropertyField::PowerConsumption, {});
  gdtfEditorPanel->SetPhysicalPropertyValidation(
      GdtfPhysicalPropertyField::Weight, {});
}

// Stores a supported panel edit in the session and mirrors dirty state.
bool FixtureEditDialog::SetSessionValue(gdtf::GdtfFieldId fieldId,
                                        const std::string &value) {
  if (!gdtfEditSession)
    return false;
  const bool accepted = gdtfEditSession->SetValue(fieldId, value);
  if (!accepted) {
    rejectedSessionInputs[fieldId] = "Enter a valid GDTF editor value.";
    if (fieldId == gdtf::GdtfFieldId::PowerConsumption)
      gdtfEditorPanel->SetPhysicalPropertyValidation(
          GdtfPhysicalPropertyField::PowerConsumption,
          "Enter a valid numeric power value.");
    else if (fieldId == gdtf::GdtfFieldId::Weight)
      gdtfEditorPanel->SetPhysicalPropertyValidation(
          GdtfPhysicalPropertyField::Weight, "Enter a valid numeric weight.");
    return false;
  }
  rejectedSessionInputs.erase(fieldId);
  ClearSessionValidation();
  for (const auto &entry : rejectedSessionInputs) {
    if (entry.first == gdtf::GdtfFieldId::PowerConsumption)
      gdtfEditorPanel->SetPhysicalPropertyValidation(
          GdtfPhysicalPropertyField::PowerConsumption, entry.second);
    else if (entry.first == gdtf::GdtfFieldId::Weight)
      gdtfEditorPanel->SetPhysicalPropertyValidation(
          GdtfPhysicalPropertyField::Weight, entry.second);
  }
  return true;
}

// Validates session state before any legacy apply mutation starts.
bool FixtureEditDialog::ValidateSessionBeforeApply() {
  if (!gdtfEditSession)
    return true;
  ClearSessionValidation();
  if (!rejectedSessionInputs.empty()) {
    wxMessageBox(_("Fix malformed GDTF editor values before applying."),
                 _("GDTF validation"), wxOK | wxICON_WARNING, this);
    return false;
  }
  const auto diagnostics = gdtfEditSession->Validate();
  if (diagnostics.empty())
    return true;
  std::string message = "Fix GDTF editor validation errors before applying.";
  for (const auto &diagnostic : diagnostics) {
    message += "\n- " + diagnostic.message;
    if (diagnostic.fieldId == gdtf::GdtfFieldId::FixtureTypeName)
      gdtfEditorPanel->SetIdentityFieldValidation(
          GdtfTypeIdentityField::FixtureTypeName, diagnostic.message);
    else if (diagnostic.fieldId == gdtf::GdtfFieldId::PowerConsumption)
      gdtfEditorPanel->SetPhysicalPropertyValidation(
          GdtfPhysicalPropertyField::PowerConsumption, diagnostic.message);
    else if (diagnostic.fieldId == gdtf::GdtfFieldId::Weight)
      gdtfEditorPanel->SetPhysicalPropertyValidation(
          GdtfPhysicalPropertyField::Weight, diagnostic.message);
  }
  wxMessageBox(wxString::FromUTF8(message), _("GDTF validation"),
               wxOK | wxICON_WARNING, this);
  return false;
}

// Handles selecting a replacement GDTF source and refreshing dependent presentations.
void FixtureEditDialog::OnBrowse(wxCommandEvent &) {
  wxString fixDir =
      wxString::FromUTF8(ProjectUtils::GetWritableLibraryPath("fixtures"));
  wxFileDialog fdlg(this, _("Select GDTF file"), fixDir, wxEmptyString, "*.gdtf",
                    wxFD_OPEN | wxFD_FILE_MUST_EXIST);
  if (fdlg.ShowModal() != wxID_OK)
    return;
  if (!gdtfEditSession->BuildApplyRequest().changedDocumentFields.empty() || !rejectedSessionInputs.empty()) {
    wxMessageBox(_("Apply or discard definition edits before changing the source."), _("GDTF update"), wxOK, this);
    return;
  }
  const auto &scene = GetDefaultGuiConfigServices().LegacyConfigManager().GetScene();
  if (!scene.fixtures.contains(targetUuid)) return;
  gdtf::ProjectFixtureGdtfContextInput input;
  input.fixture = scene.fixtures.at(targetUuid);
  input.resolvedGdtfPath = PathFromWxString(fdlg.GetPath());
  input.editorSourceFileReference = PathUtils::PathToUtf8(input.resolvedGdtfPath);
  if (input.resolvedGdtfPath == GetActiveResolvedGdtfPath()) return;
  input.document = gdtf::LoadGdtfDocument(input.resolvedGdtfPath);
  if (!input.document.Valid()) {
    wxMessageBox(_("Unresolved resource"), _("GDTF update"), wxOK | wxICON_WARNING, this);
    return;
  }
  input.sourceKind = IsUserFixtureLibraryPath(input.editorSourceFileReference)
                         ? gdtf::GdtfSourceKind::PerastageFixtureLibraryFile
                         : gdtf::GdtfSourceKind::Unknown;
  input.writePolicy = gdtf::GdtfWritePolicy::CreateDerivativeBeforeMutation;
  gdtfEditSession->RebindContextPreservingValues(gdtf::BuildProjectFixtureGdtfEditorContext(input));
  pendingSelectedGdtfPath = input.resolvedGdtfPath;
  cachedModeChannelSource.clear();
  wheelBitmapCache.Clear();
  const auto reference = PathUtils::PathToUtf8(pendingSelectedGdtfPath);
  sourceFingerprint = gui::BuildGdtfSourceFingerprint(pendingSelectedGdtfPath);
  SetSessionValue(gdtf::GdtfFieldId::SourceFileReference, reference);
  auto name = GetGdtfFixtureName(reference);
  if (name.empty()) name = fdlg.GetFilename().ToStdString(wxConvUTF8);
  SetSessionValue(gdtf::GdtfFieldId::FixtureTypeName, name);
  const auto modes = GetGdtfModes(reference);
  const auto mode = gdtfEditSession->CurrentValues().modeName.value_or("");
  if (std::find(modes.begin(), modes.end(), mode) == modes.end())
    SetSessionValue(gdtf::GdtfFieldId::ModeName, modes.empty() ? "" : modes.front());
  RefreshDefinition();
  UpdateChannels();
  UpdateVisualizers();
  UpdateMetadataSummary();
}

// Refreshes each fixture preview from the active resolved GDTF resource.
void FixtureEditDialog::UpdateVisualizers() {
  const std::string path = PathUtils::PathToUtf8(GetActiveResolvedGdtfPath());
  if (symbolComparison) {
    std::string projectSource;
    const auto &fixtures = GetDefaultGuiConfigServices().LegacyConfigManager().GetScene().fixtures;
    if (panel && row >= 0 && static_cast<size_t>(row) < panel->rowUuids.size()) {
      const auto selected = fixtures.find(panel->rowUuids[row]);
      if (selected != fixtures.end())
        projectSource = symbols::BuildProjectFixtureSymbolSource(selected->second);
    }
    symbolComparison->SetArchivePath(path, projectSource);
  }
  if (fixtureThumbnailPreview)
    fixtureThumbnailPreview->SetArchivePath(path);
}

void FixtureEditDialog::UpdateMetadataSummary() {
  const std::string path = PathUtils::PathToUtf8(GetActiveResolvedGdtfPath());
  GdtfMetadataSummary metadata;
  if (LoadGdtfMetadataSummary(path, metadata)) {
    if (gdtfEditorPanel)
      gdtfEditorPanel->SetMetadata(metadata);
  } else if (gdtfEditorPanel) {
    gdtfEditorPanel->SetMetadataUnavailable();
  }
  Layout();
}

// Updates the cached hierarchical mode browser and channel footprint presentation.
void FixtureEditDialog::UpdateChannels(bool markChannelCountDirty) {
  const std::filesystem::path gdtfPath = GetActiveResolvedGdtfPath();
  wxString mode = gdtfEditorPanel ? wxString::FromUTF8(gdtfEditorPanel->GetSelectedMode()) : wxString();
  if (preview)
    preview->LoadFixture(PathUtils::PathToUtf8(gdtfPath));
  if (gdtfPath.empty() || mode.empty()) {
    if (gdtfEditorPanel) {
      gdtfEditorPanel->ClearModeDetails();
      gdtfEditorPanel->SetInspectionData(nullptr, nullptr);
    }
    return;
  }
  if (cachedModeChannelSource != gdtfPath)
    ReloadModeChannelDocument();
  const std::string modeName(mode.ToUTF8());
  const auto &scene = GetDefaultGuiConfigServices().LegacyConfigManager().GetScene();
  if (instance && scene.fixtures.contains(targetUuid)) {
    auto preview = scene.fixtures.at(targetUuid);
    preview.gdtfMode = modeName;
    preview.gdtfSpec = PathUtils::PathToUtf8(gdtfPath);
    instance->PatchMode(scene, preview);
  }
  const auto *modeNode = cachedModeChannelDocument.FindMode(modeName);
  if (gdtfEditorPanel) {
    const auto channelSummary = BuildGdtfModeChannelSummaryPresentation(modeNode);
    gdtfEditorPanel->SetInspectionData(modeNode, &cachedWheelCatalog);
    gdtfEditorPanel->SetModeBrowserNodes(BuildGdtfModeBrowserPresentation(modeNode));
    gdtfEditorPanel->SetChannels(channelSummary);
  }
  const int chCount = modeNode ? modeNode->calculatedFootprint
                               : GetGdtfModeChannelCount(PathUtils::PathToUtf8(gdtfPath), modeName);
  if (gdtfEditorPanel)
    gdtfEditorPanel->SetChannelCount(chCount >= 0 ? std::string(wxString::Format("%d", chCount).ToUTF8()) : std::string());
  (void)markChannelCountDirty;
}

// Enriches wheel inspection rows with lazy media thumbnails and color swatches.
GdtfWheelInspectorPresentation FixtureEditDialog::BuildWheelInspectorVisualPresentation(
    const GdtfWheelInspectorPresentation &presentation) {
  GdtfWheelInspectorPresentation enriched = presentation;
  const std::filesystem::path gdtfPath = GetActiveResolvedGdtfPath();
  const std::string sourceId = gui::BuildGdtfSourceFingerprint(gdtfPath);
  std::vector<std::filesystem::path> resourceRoots;
  const std::string extractedRoot = GetCachedGdtfExtractionDirectory(PathUtils::PathToUtf8(gdtfPath));
  if (!extractedRoot.empty())
    resourceRoots.push_back(PathUtils::PathFromUtf8(extractedRoot));
  auto applyColor = [](GdtfWheelInspectorSlotPresentation &slot) {
    if (slot.rawColor.empty())
      return;
    const auto cie = gdtf::ParseGdtfColorCie(slot.rawColor, gdtf::GdtfValueOrigin::Explicit);
    const auto srgb = gdtf::ConvertCieXyyToSrgb(cie);
    if (!srgb.valid)
      return;
    slot.swatch = wxColour(static_cast<unsigned char>(std::clamp(srgb.red, 0.0, 1.0) * 255.0),
                           static_cast<unsigned char>(std::clamp(srgb.green, 0.0, 1.0) * 255.0),
                           static_cast<unsigned char>(std::clamp(srgb.blue, 0.0, 1.0) * 255.0));
    slot.hasSwatch = true;
  };

  enriched.previewStatus = "No wheel slot preview is available for the current mapping.";
  for (auto &slot : enriched.slots) {
    applyColor(slot);
    std::vector<std::pair<std::string, std::string>> resourceAttempts;
    if (!slot.mediaResource.empty())
      resourceAttempts.push_back({"standard MediaFileName", slot.mediaResource});
    if (!slot.graphicResource.empty() && slot.graphicResource != slot.mediaResource)
      resourceAttempts.push_back({"compatibility graphic resource", slot.graphicResource});
    std::string slotStatus;
    std::string selectedStatus;
    if (!resourceAttempts.empty() && gdtfPath.empty()) {
      slotStatus = "Resource resolution/read failed. Active GDTF source path is unavailable.";
      if (slot.selected)
        selectedStatus = slotStatus;
    }
    for (const auto &[resourceOrigin, resource] : resourceAttempts) {
      if (resource.empty() || gdtfPath.empty())
        continue;
      const auto resourceRead = gdtf::ReadGdtfArchiveResource(
          gdtfPath, resource, 4ull * 1024ull * 1024ull, resourceRoots);
      std::string status = "Raw resource (" + resourceOrigin + "): " + resource;
      bool decodedThumbnail = false;
      if (resourceRead.Success()) {
        const auto thumb = wheelBitmapCache.GetOrCreate(sourceId, resourceRead.entryPath,
                                                        resourceRead.bytes, wxSize(48, 48),
                                                        wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
        decodedThumbnail = thumb.decoded;
        status += "\nResolved archive entry: " + resourceRead.entryPath;
        const bool standardCanonical = resourceOrigin == "standard MediaFileName" &&
                                       resourceRead.entryPath == "wheels/" + resource + ".png";
        if (resourceRead.filesystemFallback)
          status += "\nResolution: extracted resource folder fallback";
        else if (standardCanonical)
          status += "\nResolution: standard canonical wheel resource";
        else
          status += resourceRead.caseInsensitiveFallback ? "\nResolution: compatibility fallback"
                                                         : "\nResolution: exact supplied path";
        status += "\nResource bytes: " + std::to_string(resourceRead.size);
        status += "\nDecode result: " + thumb.diagnostic;
        if (thumb.decoded) {
          status += "\nImage dimensions: " + std::to_string(thumb.sourceWidth) + "x" + std::to_string(thumb.sourceHeight);
          slot.thumbnail = thumb.bitmap;
          slot.hasThumbnail = true;
          const auto preview = wheelBitmapCache.GetOrCreate(
              sourceId, resourceRead.entryPath, resourceRead.bytes, wxSize(180, 180),
              wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
          if (preview.decoded) {
            slot.preview = preview.bitmap;
            slot.hasPreview = true;
          } else {
            status += "\nLarge preview decode failed: " + preview.diagnostic;
          }
        }
      } else {
        status += "\nResource resolution/read failed.";
        for (const auto &diagnostic : resourceRead.diagnostics)
          status += "\n" + diagnostic.message;
      }
      slotStatus += slotStatus.empty() ? status : "\n\n" + status;
      if (slot.selected) {
        selectedStatus += selectedStatus.empty() ? status : "\n\n" + status;
        if (resourceRead.Success()) {
          if (slot.hasPreview && !enriched.hasActivePreview) {
            enriched.activePreview = slot.preview;
            enriched.hasActivePreview = true;
          } else if (!slot.hasPreview) {
            selectedStatus += "\nActive preview decode failed or unavailable.";
          }
        }
      }
      if (decodedThumbnail)
        break;
    }
    if (resourceAttempts.empty() && slot.hasSwatch) {
      slotStatus = "Approximate CIE xyY color preview: " + slot.rawColor;
      if (slot.selected)
        selectedStatus = slotStatus;
    }
    if (!slotStatus.empty())
      slot.previewStatus = slotStatus;
    if (slot.selected && !selectedStatus.empty())
      enriched.previewStatus = selectedStatus;
    if (slot.selected && slot.hasSwatch && !enriched.hasActivePreview && resourceAttempts.empty()) {
      enriched.activeSwatch = slot.swatch;
      enriched.hasActiveSwatch = true;
      enriched.previewStatus = "Approximate CIE xyY color preview: " + slot.rawColor;
    }
  }
  return enriched;
}

// Reloads the cached hierarchical GDTF mode/channel document for the active source.
void FixtureEditDialog::ReloadModeChannelDocument() {
  cachedModeChannelSource.clear();
  cachedModeChannelDocument = {};
  cachedWheelCatalog = {};
  wheelBitmapCache.Clear();
  const std::filesystem::path gdtfPath = GetActiveResolvedGdtfPath();
  if (gdtfPath.empty())
    return;
  auto archive = gdtf::ReadGdtfArchive(gdtfPath);
  if (!archive.Success())
    return;
  cachedModeChannelDocument = gdtf::ReadGdtfModeChannelDocument(archive.descriptionXml);
  cachedWheelCatalog = gdtf::ReadGdtfWheelCatalog(archive.descriptionXml);
  cachedModeChannelSource = gdtfPath;
}

// Saves the Fixture Edit visual layout preferences on dialog close paths.
void FixtureEditDialog::SaveLayoutPreferences() {
  auto &config = GetDefaultGuiConfigServices().LegacyConfigManager();
  gui::gdtf_layout::FixtureLayoutPreferences preferences;
  preferences.dialogSize = GetSize();
  if (contextSplitter)
    preferences.contextRatio = gui::gdtf_layout::SashToRatio(
        contextSplitter->GetSashPosition(), contextSplitter->GetClientSize().GetWidth(), 0.2);
  if (visualSplitter)
    preferences.visualRatio = gui::gdtf_layout::SashToRatio(
        visualSplitter->GetSashPosition(), visualSplitter->GetClientSize().GetWidth(), 0.75);
  if (gdtfEditorPanel) {
    preferences.gdtfRatio = gdtfEditorPanel->GetTwoPaneSplitterRatio();
    preferences.modeBrowserRatio = gdtfEditorPanel->GetModeBrowserSplitterRatio();
  }
  if (visualNotebook)
    preferences.visualTab = visualNotebook->GetSelection();
  gui::gdtf_layout::SaveFixtureLayoutPreferences(config, preferences);
}

// Restores Fixture Edit size, splitters, and visual tab with display clamping.
void FixtureEditDialog::RestoreLayoutPreferences() {
  auto &config = GetDefaultGuiConfigServices().LegacyConfigManager();
  const auto preferences = gui::gdtf_layout::LoadFixtureLayoutPreferences(config, this);
  SetSize(preferences.dialogSize);
  Layout();
  if (contextSplitter)
    contextSplitter->SetSashPosition(gui::gdtf_layout::RatioToSash(
        contextSplitter->GetClientSize().GetWidth(),
        gui::gdtf_layout::MinimumContextPaneWidth(this),
        gui::gdtf_layout::MinimumWorkspacePaneWidth(this), preferences.contextRatio));
  if (visualSplitter)
    visualSplitter->SetSashPosition(gui::gdtf_layout::RatioToSash(
        visualSplitter->GetClientSize().GetWidth(),
        gui::gdtf_layout::MinimumWorkspacePaneWidth(this),
        gui::gdtf_layout::MinimumVisualPaneWidth(this), preferences.visualRatio));
  if (gdtfEditorPanel) {
    gdtfEditorPanel->SetTwoPaneSplitterRatio(preferences.gdtfRatio);
    gdtfEditorPanel->SetModeBrowserSplitterRatio(preferences.modeBrowserRatio);
  }
  if (visualNotebook)
    visualNotebook->SetSelection(preferences.visualTab);
}

void FixtureEditDialog::OnApply(wxCommandEvent &) { ApplyChanges(); }

void FixtureEditDialog::OnOk(wxCommandEvent &) {
  if (!ApplyChanges())
    return;
  SaveLayoutPreferences();
  EndModal(wxID_OK);
}

void FixtureEditDialog::OnCancel(wxCommandEvent &) {
  SaveLayoutPreferences();
  EndModal(wxID_CANCEL);
}

// Applies fixture edits only after GDTF adapter preparation succeeds.
bool FixtureEditDialog::ApplyChanges() {
  if (!panel)
    return true;
  if (!instance->Dirty() && !gdtfEditSession->IsDirty() && rejectedSessionInputs.empty())
    return true;
  if ((gdtfEditSession->IsDirty() || !rejectedSessionInputs.empty()) && !ValidateSessionBeforeApply()) return false;
  auto &config = GetDefaultGuiConfigServices().LegacyConfigManager();
  const auto access = config.GetSceneAccessRevision();
  const auto current = [&] {
    return config.GetSceneEpoch() == sceneEpoch && config.GetRenderRevision() == sceneRevision &&
           config.GetSceneAccessRevision() == access &&
           gui::BuildGdtfSourceFingerprint(GetActiveResolvedGdtfPath()) == sourceFingerprint;
  };
  if (!current() || !config.GetScene().fixtures.contains(targetUuid)) {
    wxMessageBox(_("The scene or GDTF changed. Reopen the fixture."), _("Edit Fixture"), wxOK, this);
    return false;
  }
  const perastage::scene_identity::ObjectReference target{
      perastage::scene_identity::ObjectKind::Fixture, targetUuid};
  if (!gui::organization::CheckTargetsEditable(*this, config, std::span(&target, 1), false))
    return false;
  auto draft = config.GetScene();
  if (instance->Dirty() && !instance->Stage(draft, config, target)) {
    wxMessageBox(_("Check the fixture identifiers, patch, transform and organization."), _("Edit Fixture"), wxOK, this);
    return false;
  }
  perastage::organization::PositionKeys changedWeightPositions;
  if (gdtfEditSession->IsDirty()) {
    auto request = gdtfEditSession->BuildApplyRequest();
    request.createFixtureVariant = variant->GetValue();
    gdtf::ProjectFixtureGdtfApplyInput input{request, &draft.fixtures, PathUtils::PathFromUtf8(draft.basePath)};
    input.stillCurrent = current;
    if (!request.changedDocumentFields.empty()) {
      input.preview = gdtf::ProjectFixtureGdtfApplyAdapter::Plan(input);
      if (!input.preview->error.empty()) {
        wxMessageBox(wxString::FromUTF8(input.preview->error), _("GDTF update"), wxOK, this);
        return false;
      }
      if (!ConfirmDefinition(input.preview->targets.size()) ||
          !current()) return false;
    }
    gdtf::ProjectFixtureGdtfApplyAdapter adapter(gui::MakeFixtureGdtfApplyServices(config));
    auto result = adapter.Apply(input);
    if (!result.common.success) {
      wxMessageBox(result.common.diagnostics.empty() ? _("GDTF update") :
                   wxString::FromUTF8(result.common.diagnostics.front()), _("GDTF update"), wxOK | wxICON_WARNING, this);
      return false;
    }
    for (auto &[id, fixture] : result.updatedFixtures)
      draft.fixtures.at(id) = std::move(fixture);
    const perastage::organization::PositionIndex positions(draft);
    for (const auto &id : result.weightChangedFixtureUuids)
      changedWeightPositions.insert(positions.For(draft.fixtures.at(id)));
  }
  config.PushUndoState("Edit fixture");
  config.GetScene() = std::move(draft);
  const auto &fixture = config.GetScene().fixtures.at(targetUuid);
  if (instance->VisualChanged())
    GdtfDictionary::UpdateVisualColor(fixture.typeName, fixture.visualColorHex);
  instance->AcceptBaseline(config.GetScene(), fixture);
  applied = true;
  HoistLoadRecalculationPrompt::PromptAndApply(config, panel, changedWeightPositions);
  panel->ReloadData();
  panel->RestoreTableSelection({targetUuid});
  gui::sceneviewrefresh::RefreshSceneViewsAfterTableEdit(panel, gui::sceneviewrefresh::SceneUpdateScope::Full);
  sceneRevision = config.GetRenderRevision();
  const auto targetRow = panel->identityIndex.ModelRowForUuid(targetUuid);
  if (!targetRow) {
    CallAfter([this] { if (IsModal()) EndModal(wxID_OK); });
    return true;
  }
  row = static_cast<int>(*targetRow);
  pendingSelectedGdtfPath.clear();
  cachedModeChannelSource.clear();
  wheelBitmapCache.Clear();
  BuildEditSession();
  RefreshDefinition();
  UpdateChannels();
  UpdateVisualizers();
  UpdateMetadataSummary();
  return true;
}

bool FixtureEditDialog::ConfirmDefinition(size_t count) {
  using Field = gdtf::GdtfFieldId;
  wxString message = variant->GetValue() ? variant->GetLabel() : _("GDTF definition");
  message += "\n" + wxString::Format(_("Affected fixtures (%d)"), static_cast<int>(count));
  for (auto field : {Field::FixtureTypeDescription, Field::Weight, Field::PowerConsumption}) {
    if (!gdtfEditSession->IsFieldDirty(field)) continue;
    const auto value = [field](const auto &values) {
      return wxString::FromUTF8(gui::gdtf_binding::ValueText(values, field, "\xE2\x80\x94"));
    };
    message += "\n" + (field == Field::Weight ? _("Weight") : field == Field::PowerConsumption ? _("Power") : _("Description")) + "  " +
               value(gdtfEditSession->InitialValues()) + wxString(L" \u2192 ") + value(gdtfEditSession->CurrentValues());
    if (field == Field::Weight) message += " kg";
    if (field == Field::PowerConsumption) message += " W";
  }
  return wxMessageBox(message, _("GDTF update"), wxYES_NO | wxNO_DEFAULT, this) == wxYES;
}
