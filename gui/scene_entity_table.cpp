// This file is part of Perastage. License: GPL-3.0-or-later.
#include "scene_entity_table.h"

#include "columnutils.h"
#include "command/command_mutation_transaction.h"
#include "configmanager.h"
#include "dataview_item_identity.h"
#include "guiconfigservices.h"
#include "mainwindow.h"
#include "organization/fixture_focus.h"
#include "organization/scene_organization.h"
#include "outline_icon.h"
#include "project_mutation_host.h"
#include "properties/object_properties.h"
#include "scene_table_columns.h"
#include "sceneobjecttablepanel.h"
#include "scene_node_operations.h"
#include "table_presentation_controls.h"
#include "video_device_dialog.h"

#include <algorithm>
#include <set>
#include <tuple>
#include <utility>
#include <tinyxml2.h>
#include <wx/event.h>
#include <wx/msgdlg.h>
#include <wx/notebook.h>
#include <wx/wrapsizer.h>
#include <wx/wx.h>

namespace gui {
namespace {
using namespace perastage;
using scene_identity::ObjectKind;

wxString KindLabel(SceneObjectKind kind) {
  if (kind == SceneObjectKind::FocusPoint) return _("Focus Point");
  if (kind == SceneObjectKind::VideoScreen) return _("Video Screen");
  return _("Projector");
}

const MvrSourceNode *RetainedVideo(const MvrScene &scene, const std::string &uuid) {
  for (const auto &source : scene.sourceStructures) {
    if (!source) continue;
    const auto index = source->nodeIndex.find(uuid);
    if (index == source->nodeIndex.end()) continue;
    const auto &node = source->nodes[index->second];
    if (!node.modeled && node.valid && (node.kind == "VideoScreen" || node.kind == "Projector"))
      return &node;
  }
  return nullptr;
}

wxString Cell(const object_properties::Projection &projection, std::string_view property,
              Units::DistanceUnitSystem unit) {
  const auto field = std::ranges::find_if(projection.fields,
      [property](const auto &field) { return field.descriptor->id == property; });
  if (field == projection.fields.end()) return {};
  if (const auto *value = std::get_if<std::string>(&field->value)) return wxString::FromUTF8(*value);
  if (const auto *value = std::get_if<query::ReferenceValue>(&field->value)) return wxString::FromUTF8(value->name);
  if (const auto *value = std::get_if<std::int64_t>(&field->value)) return wxString::Format("%lld", static_cast<long long>(*value));
  if (const auto *value = std::get_if<double>(&field->value)) {
    if (field->descriptor->dimension == query::Dimension::Distance)
      return wxString::FromUTF8(Units::FormatDistanceFromMillimeters(*value, unit, Units::ValueFormatContext::Table));
    return wxString::Format("%.2f", *value);
  }
  return {};
}
} // namespace

SceneEntityTable::SceneEntityTable(wxWindow &parent, IGuiConfigServices &services,
                                   tables::Id id)
    : wxPanel(&parent), services_(services), id_(id),
      table_(new wxDataViewListCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxDV_MULTIPLE)) {
  SetName(wxString::FromUTF8(tables::GetSchema(id).key));
  auto *sizer = new wxBoxSizer(wxVERTICAL);
  auto *actions = new wxWrapSizer(wxHORIZONTAL);
  const auto add = [&](const wxString &label, const char *icon, auto invoke) {
    auto *button = CreateOutlineAction(this, wxID_ANY, label, icon);
    button->Bind(wxEVT_BUTTON, [invoke](wxCommandEvent &) { invoke(); });
    actions->Add(button, 0, wxRIGHT, FromDIP(4));
  };
  if (id == tables::Id::FocusPoints) {
    add(_("Add"), "file-plus", [] {
      if (auto *window = MainWindow::Instance()) window->AddStandardSceneObject(SceneObjectKind::FocusPoint);
    });
    add(_("Select linked fixtures"), "spotlight", [this] { SelectLinkedFixtures(); });
  } else {
    add(_("Add screen"), "monitor", [] {
      if (auto *window = MainWindow::Instance()) window->AddStandardSceneObject(SceneObjectKind::VideoScreen);
    });
    add(_("Add projector"), "projector", [] {
      if (auto *window = MainWindow::Instance()) window->AddStandardSceneObject(SceneObjectKind::Projector);
    });
  }
  add(_("Inspect"), "eye", [this] { Inspect(); });
  add(_("Delete"), "trash-2", [this] { DeleteSelection(); });
  sizer->Add(actions, 0, wxEXPAND | wxALL, FromDIP(4));
  const auto labels = scene_tables::Labels(id);
  scene_tables::AppendColumns(*table_, id, labels, true);
  scene_tables::AddTablePresentationControls(*sizer, *table_, id, services.Preferences());
  sizer->Add(table_, 1, wxEXPAND);
  SetSizer(sizer);
  table_->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, [this](wxDataViewEvent &) { SelectFromTable(); });
  table_->Bind(wxEVT_DATAVIEW_ITEM_ACTIVATED, [this](wxDataViewEvent &) { Inspect(); });
  subscription_ = services_.LegacyConfigManager().SubscribeChanges([this](auto change) {
    if (change == ConfigManager::Change::Selection) QueueRefresh(false);
    if (change == ConfigManager::Change::Scene || change == ConfigManager::Change::SceneAccess ||
        change == ConfigManager::Change::Preferences) QueueRefresh(true);
  });
  QueueRefresh(true);
}

SceneEntityTable::~SceneEntityTable() {
  services_.LegacyConfigManager().UnsubscribeChanges(subscription_);
}

SceneEntityTable *SceneEntityTable::Active() {
  const auto *objects = SceneObjectTablePanel::Instance();
  auto *book = objects ? dynamic_cast<wxNotebook *>(objects->GetParent()) : nullptr;
  return book ? dynamic_cast<SceneEntityTable *>(book->GetCurrentPage()) : nullptr;
}

viewport_interaction_scope::SceneObjectScope SceneEntityTable::ActiveSceneObjectScope() {
  using viewport_interaction_scope::SceneObjectScope;
  if (const auto *entities = Active())
    return entities->id_ == tables::Id::FocusPoints ? SceneObjectScope::FocusPoints
                                                   : SceneObjectScope::Video;
  const auto *objects = SceneObjectTablePanel::Instance();
  return objects && objects->IsActivePage() ? SceneObjectScope::Objects : SceneObjectScope::All;
}

bool SceneEntityTable::IsActivePage() const {
  const auto *book = dynamic_cast<const wxNotebook *>(GetParent());
  return book && book->GetCurrentPage() == this;
}

void SceneEntityTable::QueueRefresh(bool rebuild) {
  reloadPending_ |= rebuild;
  if (!IsActivePage() || refreshPending_) return;
  refreshPending_ = true;
  CallAfter([this] {
    refreshPending_ = false;
    if (!IsActivePage()) return;
    if (std::exchange(reloadPending_, false)) Reload();
    else SyncSelection();
  });
}

void SceneEntityTable::Reload() {
  const auto &config = services_.LegacyConfigManager();
  const auto &scene = config.GetScene();
  const auto &access = config.GetSceneAccessIndex();
  const auto units = Units::ParseDistanceUnitSystem(config.GetValue("ui_distance_unit_system"));
  const auto columns = tables::GetSchema(id_).columns;
  ColumnUtils::SetModelTitles(*table_, scene_tables::Labels(id_, units));
  const bool focus = id_ == tables::Id::FocusPoints;
  const auto links = focus ? organization::IndexFixtureFocus(scene) : organization::FocusLinks{};
  wxEventBlocker blocker(table_, wxEVT_DATAVIEW_SELECTION_CHANGED);
  table_->Freeze();
  table_->DeleteAllItems();
  identities_.Clear();
  wxUIntPtr key = 0;
  const auto append = [&](const std::string &uuid, const auto &cells) {
    wxVector<wxVariant> row;
    for (const auto &column : columns) row.push_back(cells(column.id));
    table_->AppendItem(row, ++key);
    identities_.Add(key, uuid);
  };
  std::vector<std::string> ids;
  for (const auto &[uuid, object] : scene.sceneObjects)
    if (focus ? object.kind == SceneObjectKind::FocusPoint : IsVideoDevice(object.kind)) ids.push_back(uuid);
  std::ranges::sort(ids, [&](const auto &a, const auto &b) {
    return std::tie(scene.sceneObjects.at(a).name, a) < std::tie(scene.sceneObjects.at(b).name, b);
  });
  for (const auto &uuid : ids) {
    const auto &object = scene.sceneObjects.at(uuid);
    const scene_identity::ObjectReference ref{ObjectKind::SceneObject, uuid};
    const auto projection = object_properties::Inspect(scene, std::span(&ref, 1), access, {}, &links);
    append(uuid, [&](std::string_view property) -> wxString {
      if (property == "object.uuid") return wxString::FromUTF8(uuid);
      if (property == "object.standard_type") return KindLabel(object.kind);
      if (property == "video.edit_status") return projection.protectedCount ? _("Locked") : _("Editable");
      return Cell(projection, property, units);
    });
  }
  std::set<std::string> seen;
  if (!focus)
    for (const auto &structure : scene.sourceStructures) {
      if (!structure) continue;
      for (const auto &node : structure->nodes) {
        if (node.modeled || !node.valid || (node.kind != "VideoScreen" && node.kind != "Projector") ||
            scene.sceneObjects.contains(node.uuid) || !seen.insert(node.uuid).second) continue;
        tinyxml2::XMLDocument xml;
        xml.Parse(node.xml.c_str());
        const auto *element = xml.RootElement();
        append(node.uuid, [&](std::string_view property) -> wxString {
          if (property == "object.uuid") return wxString::FromUTF8(node.uuid);
          if (property == "object.name") {
            const auto *name = element ? element->Attribute("name") : nullptr;
            return name ? wxString::FromUTF8(name) : wxString{};
          }
          if (property == "object.standard_type") return node.kind == "Projector" ? _("Projector") : _("Video Screen");
          if (property == "video.edit_status") return _("Retained (read only)");
          return {};
        });
      }
    }
  SyncSelection();
  table_->Thaw();
}

std::vector<std::string> SceneEntityTable::Selected(bool modeledOnly) const {
  wxDataViewItemArray items;
  table_->GetSelections(items);
  std::vector<std::string> selected;
  const auto &scene = services_.LegacyConfigManager().GetScene();
  for (const auto &item : items) {
    const auto id = identities_.UuidForKey(StableItemKey(*table_, item));
    if (!id.empty() && (!modeledOnly || scene.sceneObjects.contains(id))) selected.push_back(id);
  }
  return selected;
}

void SceneEntityTable::SyncSelection() {
  const auto &selected = services_.LegacyConfigManager().GetSelectedSceneObjects();
  std::set<std::string> ids(selected.begin(), selected.end());
  if (selected.empty() && id_ == tables::Id::VideoDevices &&
      Selected(true).empty() && !Selected(false).empty()) return;
  wxEventBlocker blocker(table_, wxEVT_DATAVIEW_SELECTION_CHANGED);
  table_->UnselectAll();
  for (unsigned row = 0; row < table_->GetItemCount(); ++row) {
    const auto item = table_->RowToItem(row);
    if (ids.contains(identities_.UuidForKey(StableItemKey(*table_, item)))) table_->Select(item);
  }
}

void SceneEntityTable::SelectFromTable() {
  const auto selected = Selected(true);
  if (auto *window = MainWindow::Instance())
    window->RefreshAfterToolSelectionUpdate({.sceneObjects = selected});
}

void SceneEntityTable::Inspect() {
  const auto selected = Selected(false);
  if (selected.size() == 1) Inspect(selected.front());
}

void SceneEntityTable::Inspect(const std::string &uuid) {
  auto &config = services_.LegacyConfigManager();
  if (const auto *retained = RetainedVideo(config.GetScene(), uuid)) {
    wxDialog dialog(this, wxID_ANY, _("Retained video device"));
    auto *layout = new wxBoxSizer(wxVERTICAL);
    layout->Add(new wxStaticText(&dialog, wxID_ANY,
        _("Source hierarchy or auxiliary fields are retained. Geometry is unavailable in the viewport.")),
        0, wxALL, FromDIP(8));
    layout->Add(new wxTextCtrl(&dialog, wxID_ANY, wxString::FromUTF8(retained->xml), wxDefaultPosition,
        FromDIP(wxSize(560, 220)), wxTE_READONLY | wxTE_MULTILINE), 1, wxEXPAND | wxALL, FromDIP(8));
    layout->Add(dialog.CreateSeparatedButtonSizer(wxOK), 0, wxEXPAND | wxALL, FromDIP(8));
    dialog.SetSizerAndFit(layout);
    dialog.ShowModal();
  } else if (id_ == tables::Id::VideoDevices) {
    gui::InspectOrEditVideoDevice(*this, config, uuid);
  } else if (auto *window = MainWindow::Instance()) {
    window->RefreshAfterToolSelectionUpdate({.sceneObjects = {uuid}});
    window->ShowSceneObjectProperties();
  }
}

void SceneEntityTable::SelectLinkedFixtures() {
  const auto points = Selected(true);
  const auto links = organization::IndexFixtureFocus(services_.LegacyConfigManager().GetScene());
  scene_grouping::ObjectSelection selection;
  for (const auto &point : points)
    if (auto found = links.find(point); found != links.end())
      selection.fixtures.insert(selection.fixtures.end(), found->second.begin(), found->second.end());
  if (!selection.fixtures.empty())
    if (auto *window = MainWindow::Instance()) window->RefreshAfterToolSelectionUpdate(selection);
}

void SceneEntityTable::DeleteSelection() {
  auto &config = services_.LegacyConfigManager();
  config.CancelScenePreview();
  const auto selected = Selected(true);
  if (selected.empty() || selected.size() != Selected(false).size()) return;
  const auto epoch = config.GetSceneEpoch(), revision = config.GetRenderRevision();
  const auto accessRevision = config.GetSceneAccessRevision(), selectionRevision = config.GetSelectionRevision();
  auto &scene = config.GetScene();
  std::vector<scene_grouping::SceneTransformTarget> nodes;
  for (const auto &id : selected) nodes.push_back({MvrNodeType::SceneObject, id});
  const auto affected = scene_node_operations::RemovalAffectedTargets(scene, nodes);
  if (config.GetSceneAccessIndex().ValidateNodes(affected, true, false)) {
    wxMessageBox(_("The selection contains protected scene elements."), _("Delete"), wxOK, this);
    return;
  }
  const auto dependents = scene_node_operations::SurvivingFocusDependents(scene, nodes);
  if (!dependents.empty() && wxMessageBox(wxString::Format(wxPLURAL(
          "Delete the focus selection and clear %zu fixture reference?",
          "Delete the focus selection and clear %zu fixture references?", dependents.size()),
          dependents.size()), _("Focus Points"), wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES) return;
  if (epoch != config.GetSceneEpoch() || revision != config.GetRenderRevision() ||
      accessRevision != config.GetSceneAccessRevision() || selectionRevision != config.GetSelectionRevision()) return;
  scene_grouping::ObjectSelection selection{config.GetSelectedFixtures(), config.GetSelectedTrusses(),
      config.GetSelectedSupports(), config.GetSelectedSceneObjects(), config.GetSelectedGroupObjects()};
  GuiProjectMutationHost host(config);
  command::ExecutionContext context{scene, selection, host};
  command::MutationTransaction mutation(context);
  if (!scene_node_operations::RemoveNodes(scene, nodes, true).changed) return;
  config.SetSelectedSceneObjects({});
  mutation.Commit({true, false}, "delete scene elements");
  if (auto *window = MainWindow::Instance()) window->RefreshAfterPublishedSceneUpdate(true);
}
} // namespace gui
