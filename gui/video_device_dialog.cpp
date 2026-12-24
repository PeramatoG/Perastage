// This file is part of Perastage. License: GPL-3.0-or-later.
#include "video_device_dialog.h"

#include "command/command_mutation_transaction.h"
#include "configmanager.h"
#include "filesystem_path_utils.h"
#include "gdtf_archive_reader.h"
#include "mainwindow.h"
#include "organization/scene_organization.h"
#include "project_mutation_host.h"
#include "runtime_storage.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <set>
#include <tinyxml2.h>
#include <wx/choice.h>
#include <wx/filedlg.h>
#include <wx/listbox.h>
#include <wx/msgdlg.h>
#include <wx/wx.h>

namespace gui {
namespace {
constexpr MvrVideoSourceType kTypes[]{MvrVideoSourceType::Ndi, MvrVideoSourceType::File,
    MvrVideoSourceType::Citp, MvrVideoSourceType::CaptureDevice};
constexpr MvrProjectionScale kScales[]{MvrProjectionScale::KeepRatio,
    MvrProjectionScale::IgnoreRatio, MvrProjectionScale::KeepSizeCenter};

bool EditSource(wxWindow &owner, MvrVideoSource &source, std::set<std::string> &imports) {
  wxDialog dialog(&owner, wxID_ANY, _("Video source"), wxDefaultPosition,
                  wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
  auto *vertical = new wxBoxSizer(wxVERTICAL);
  auto *type = new wxChoice(&dialog, wxID_ANY);
  for (auto option : kTypes) type->Append(wxString::FromUTF8(MvrVideoSourceName(option)));
  type->SetSelection(static_cast<int>(source.type));
  auto *geometry = new wxTextCtrl(&dialog, wxID_ANY, wxString::FromUTF8(source.linkedGeometry));
  auto *value = new wxTextCtrl(&dialog, wxID_ANY, wxString::FromUTF8(source.value));
  auto *browse = new wxButton(&dialog, wxID_ANY, _("Browse..."));
  const auto add = [&](const wxString &label, wxWindow *control) {
    vertical->Add(new wxStaticText(&dialog, wxID_ANY, label), 0, wxLEFT | wxTOP, 8);
    vertical->Add(control, 0, wxEXPAND | wxALL, 8);
  };
  add(_("Type"), type);
  add(_("Linked geometry"), geometry);
  add(_("Source"), value);
  vertical->Add(browse, 0, wxLEFT | wxBOTTOM, 8);
  vertical->Add(dialog.CreateSeparatedButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 8);
  dialog.SetSizerAndFit(vertical);
  dialog.SetMinSize(dialog.GetSize());
  dialog.SetSize(dialog.FromDIP(wxSize(520, -1)).GetWidth(), dialog.GetSize().GetHeight());
  const auto update = [&] {
    const bool file = kTypes[type->GetSelection()] == MvrVideoSourceType::File;
    value->SetEditable(!file);
    browse->Enable(file);
  };
  std::string imported;
  type->Bind(wxEVT_CHOICE, [&](wxCommandEvent &) { value->Clear(); imported.clear(); update(); });
  browse->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) {
    wxFileDialog open(&dialog, _("Choose a media file"), {}, {}, wxFileSelectorDefaultWildcardStr,
                      wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (open.ShowModal() == wxID_OK) {
      value->SetValue(open.GetPath());
      imported = open.GetPath().utf8_string();
    }
  });
  update();
  while (dialog.ShowModal() == wxID_OK) {
    if (value->GetValue().empty() || geometry->GetValue().Strip(wxString::both).empty()) {
      wxMessageBox(_("Enter the linked geometry and a source or choose a media file."), _("Video source"), wxOK, &dialog);
      continue;
    }
    source = {kTypes[type->GetSelection()], geometry->GetValue().utf8_string(), value->GetValue().utf8_string()};
    if (!imported.empty() && source.type == MvrVideoSourceType::File) imports.insert(imported);
    return true;
  }
  return false;
}

bool ValidateNewGeometryLinks(const MvrScene &scene, MvrVideoDevice original,
                              MvrVideoDevice &draft, bool projector) {
  if (!draft.gdtfSpec || draft.gdtfSpec->empty()) return true;
  std::set<std::string> originalLinks, newLinks;
  VisitMvrVideoSources(original, [&](const auto &source) { originalLinks.insert(source.linkedGeometry); });
  VisitMvrVideoSources(draft, [&](const auto &source) {
    if (!originalLinks.contains(source.linkedGeometry)) newLinks.insert(source.linkedGeometry);
  });
  if (newLinks.empty()) return true;

  const auto path = PathUtils::ResolveSceneResourcePath(*draft.gdtfSpec,
      PathUtils::PathFromUtf8(scene.basePath));
  const auto archive = gdtf::ReadGdtfArchive(path);
  tinyxml2::XMLDocument xml;
  if (!archive.Success() || xml.Parse(archive.descriptionXml.c_str()) != tinyxml2::XML_SUCCESS)
    return false;
  const auto *root = xml.FirstChildElement("GDTF");
  const auto *fixtureType = root ? root->FirstChildElement("FixtureType") : nullptr;
  const auto *geometries = fixtureType ? fixtureType->FirstChildElement("Geometries") : nullptr;
  if (!geometries) return false;
  std::map<std::string, unsigned> matching;
  const auto visit = [&](auto &&self, const tinyxml2::XMLElement &parent) -> void {
    for (auto *element = parent.FirstChildElement(); element; element = element->NextSiblingElement()) {
      const auto name = element->Attribute("Name");
      const auto type = element->Attribute("BeamType");
      const std::string_view tag = element->Name();
      const bool applicable = projector ? tag == "Beam" && type && std::string_view(type) == "Rectangle"
                                        : tag == "Display";
      if (name && applicable && newLinks.contains(name)) ++matching[name];
      self(self, *element);
    }
  };
  visit(visit, *geometries);
  return std::ranges::all_of(newLinks, [&](const auto &link) {
    const auto entry = matching.find(link);
    return entry != matching.end() && entry->second == 1;
  });
}

class DeviceDialog final : public wxDialog {
public:
  DeviceDialog(wxWindow &owner, const SceneObject &object)
      : wxDialog(&owner, wxID_ANY, _("Video device sources"), wxDefaultPosition,
                 wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER), draft(*object.video),
        projector_(object.kind == SceneObjectKind::Projector) {
    auto *root = new wxBoxSizer(wxVERTICAL);
    const auto add = [&](wxWindow *control) { root->Add(control, 0, wxEXPAND | wxALL, 6); };
    auto *warning = new wxStaticText(this, wxID_ANY,
        _("Experimental: MVR video metadata only.\nVideo playback and projection simulation are not supported."));
    warning->SetForegroundColour(wxColour(220, 130, 45));
    add(warning);
    if (projector_) {
      projections_ = new wxChoice(this, wxID_ANY);
      add(projections_);
      projections_->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { RefreshSources(); });
      auto *buttons = new wxBoxSizer(wxHORIZONTAL);
      Button(*buttons, _("Add projection"), [this] {
        draft.projections.emplace_back();
        LoadProjections(static_cast<int>(draft.projections.size()) - 1);
      });
      Button(*buttons, _("Remove projection"), [this] {
        const auto index = projections_->GetSelection();
        if (index == wxNOT_FOUND) return;
        draft.projections.erase(draft.projections.begin() + index);
        LoadProjections(index);
      });
      root->Add(buttons, 0, wxLEFT, 6);
      scaling_ = new wxChoice(this, wxID_ANY);
      scaling_->Append(_("No scaling override"));
      for (auto scale : kScales) scaling_->Append(wxString::FromUTF8(MvrProjectionScaleName(scale)));
      scaling_->Append(_("Multiple scaling records (read only)"));
      add(scaling_);
      scaling_->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) {
        auto *projection = Projection();
        const int selection = scaling_->GetSelection();
        if (!projection || projection->scaling.size() > 1 || selection > 3) return;
        projection->scaling.clear();
        if (selection > 0) projection->scaling.push_back(kScales[selection - 1]);
      });
    } else {
      add(new wxStaticText(this, wxID_ANY, _("Function")));
      auto *function = new wxTextCtrl(this, wxID_ANY, wxString::FromUTF8(draft.function.value_or("")));
      add(function);
      function->Bind(wxEVT_TEXT, [this](wxCommandEvent &event) { draft.function = event.GetString().utf8_string(); });
    }
    list_ = new wxListBox(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(410, 145)),
                          0, nullptr, wxLB_SINGLE | wxLB_HSCROLL | wxLB_ALWAYS_SB);
    root->Add(list_, 1, wxEXPAND | wxALL, 6);
    auto *buttons = new wxBoxSizer(wxHORIZONTAL);
    Button(*buttons, _("Add"), [this] {
      if (projector_ && !Projection()) return;
      MvrVideoSource source;
      if (!EditSource(*this, source, imports)) return;
      if (!projector_ && !draft.sources) draft.sources.emplace();
      Sources()->push_back(std::move(source));
      RefreshSources();
    });
    Button(*buttons, _("Edit"), [this] { EditSelected(); });
    Button(*buttons, _("Delete"), [this] {
      auto *sources = Sources();
      const auto index = list_->GetSelection();
      if (!sources || index == wxNOT_FOUND) return;
      sources->erase(sources->begin() + index);
      RefreshSources();
    });
    list_->Bind(wxEVT_LISTBOX_DCLICK, [this](wxCommandEvent &) { EditSelected(); });
    root->Add(buttons, 0, wxLEFT, 6);
    root->Add(CreateSeparatedButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 8);
    SetSizerAndFit(root);
    SetMinSize(GetSize());
    const auto initial = FromDIP(wxSize(620, 420));
    SetSize(std::max(GetSize().GetWidth(), initial.GetWidth()),
            std::max(GetSize().GetHeight(), initial.GetHeight()));
    LoadProjections(0);
  }

  MvrVideoDevice draft;
  std::set<std::string> imports;

private:
  void Button(wxBoxSizer &sizer, const wxString &title, std::function<void()> invoke) {
    auto *button = new wxButton(this, wxID_ANY, title);
    button->Bind(wxEVT_BUTTON, [invoke = std::move(invoke)](wxCommandEvent &) { invoke(); });
    sizer.Add(button, 0, wxRIGHT, 5);
  }
  MvrVideoProjection *Projection() {
    const auto index = projections_ ? projections_->GetSelection() : wxNOT_FOUND;
    return index == wxNOT_FOUND ? nullptr : &draft.projections[static_cast<std::size_t>(index)];
  }
  std::vector<MvrVideoSource> *Sources() {
    if (!projector_) return draft.sources ? &*draft.sources : nullptr;
    auto *projection = Projection();
    return projection ? &projection->sources : nullptr;
  }
  void LoadProjections(int index) {
    if (projections_) {
      projections_->Clear();
      for (std::size_t i = 0; i < draft.projections.size(); ++i)
        projections_->Append(wxString::Format(_("Projection %zu"), i + 1));
      if (!draft.projections.empty())
        projections_->SetSelection(std::min(index, static_cast<int>(draft.projections.size()) - 1));
    }
    RefreshSources();
  }
  void RefreshSources() {
    list_->Clear();
    if (auto *sources = Sources())
      for (const auto &source : *sources) {
        const auto label = wxString::Format("%s / %s / %s",
            wxString::FromUTF8(MvrVideoSourceName(source.type)),
            wxString::FromUTF8(source.linkedGeometry), wxString::FromUTF8(source.value));
        list_->Append(label);
      }
    if (scaling_) {
      const auto *projection = Projection();
      const auto count = projection ? projection->scaling.size() : 0;
      const int selection = count > 1 ? 4 : count == 1 && projection->scaling.front()
          ? static_cast<int>(*projection->scaling.front()) + 1 : 0;
      scaling_->SetSelection(selection);
      scaling_->Enable(projection && count <= 1);
    }
  }
  void EditSelected() {
    const auto index = list_->GetSelection();
    auto *sources = Sources();
    if (sources && index != wxNOT_FOUND && EditSource(*this, sources->at(index), imports))
      RefreshSources();
  }

  bool projector_;
  wxChoice *projections_ = nullptr, *scaling_ = nullptr;
  wxListBox *list_ = nullptr;
};
} // namespace

void InspectOrEditVideoDevice(wxWindow &owner, ConfigManager &config, const std::string &uuid) {
  using namespace perastage;
  const auto &objects = config.GetScene().sceneObjects;
  const auto initial = objects.find(uuid);
  const scene_identity::ObjectReference ref{scene_identity::ObjectKind::SceneObject, uuid};
  if (initial == objects.end() || !initial->second.video) return;
  config.CancelScenePreview();
  const auto found = objects.find(uuid);
  if (found == objects.end() || config.GetSceneAccessIndex().Validate(std::span(&ref, 1), false, false)) return;
  const auto epoch = config.GetSceneEpoch();
  const auto revision = config.GetRenderRevision();
  const auto access = config.GetSceneAccessRevision();
  const auto selectionRevision = config.GetSelectionRevision();
  const auto original = *found->second.video;
  const bool projector = found->second.kind == SceneObjectKind::Projector;
  DeviceDialog dialog(owner, found->second);
  if (dialog.ShowModal() != wxID_OK || config.GetSceneEpoch() != epoch ||
      config.GetRenderRevision() != revision || config.GetSceneAccessRevision() != access ||
      config.GetSelectionRevision() != selectionRevision ||
      config.GetSceneAccessIndex().Validate(std::span(&ref, 1), false, false)) return;
  if (original.function == dialog.draft.function && original.sources == dialog.draft.sources &&
      original.projections == dialog.draft.projections) return;
  if (!ValidateNewGeometryLinks(config.GetScene(), original, dialog.draft, projector)) {
    wxMessageBox(_("The linked geometry must identify a unique compatible Display or rectangular Beam in the assigned GDTF."),
                 _("Video source"), wxOK | wxICON_ERROR, &owner);
    return;
  }

  namespace fs = std::filesystem;
  std::optional<runtime_storage::TemporaryWorkspace> storage;
  std::map<std::string, std::string> acquired;
  std::error_code error;
  VisitMvrVideoSources(dialog.draft, [&](auto &source) {
    if (error || source.type != MvrVideoSourceType::File || !dialog.imports.contains(source.value)) return;
    if (!storage) storage.emplace("mvr-media");
    auto [entry, added] = acquired.try_emplace(source.value);
    if (added) {
      const auto input = PathUtils::PathFromUtf8(source.value);
      const auto folder = storage->Path() / std::to_string(acquired.size());
      if (!storage->IsValid()) {
        error = std::make_error_code(std::errc::io_error);
        return;
      }
      fs::create_directory(folder, error);
      if (error) return;
      const auto output = folder / input.filename();
      fs::copy_file(input, output, error);
      entry->second = PathUtils::PathToUtf8(output);
    }
    source.value = entry->second;
  });
  if (error) {
    wxMessageBox(_("The media file could not be copied into the project."), _("Video"), wxOK | wxICON_ERROR, &owner);
    return;
  }
  auto selection = organization::MakeSelection(std::span(&ref, 1));
  GuiProjectMutationHost host(config);
  auto &scene = config.GetScene();
  command::ExecutionContext context{scene, selection, host};
  command::MutationTransaction mutation(context);
  if (storage) scene.runtimeResourceLeases.push_back(storage->TransferToSceneLease());
  scene.sceneObjects.at(uuid).video = std::move(dialog.draft);
  mutation.Commit({true, false}, "edit video sources");
  if (auto *window = MainWindow::Instance()) window->RefreshAfterPublishedSceneUpdate(false);
}
} // namespace gui
