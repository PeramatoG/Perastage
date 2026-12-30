#include "project_save_progress.h"
#include "symbols/fixture_symbol_operation_counters.h"
#include "layer_identity.h"
#include "configservices.h"
#include "archive_entry_path.h"
#include "archive_zip_transfer.h"
#include "project_archive_publication.h"
#include "project_archive_verification.h"
#include "project_recovery.h"
#include "uuidutils.h"
#include "user_preferences_save.h"
#include "filesystem_path_utils.h"
#include "apppaths.h"
#include "logger.h"
#include "startup_profile.h"
#include "project_resource_load_transaction.h"

#include "json.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <memory>
#include <sstream>
#include <string_view>
#include <unordered_set>
#include <iterator>

#include <wx/stdpaths.h>
#include <wx/log.h>
#include <wx/wfstream.h>
class wxZipStreamLink;
#include <wx/zipstrm.h>

namespace {
namespace fs = std::filesystem;

std::string Utf8StringFromPath(const fs::path &path) {
  const auto utf8 = path.u8string();
  return std::string(utf8.begin(), utf8.end());
}

// Creates a filesystem path from UTF-8 configuration text.
fs::path PathFromUtf8(const std::string &path) {
  if (path.empty())
    return {};
  return PathUtils::PathFromUtf8(path);
}

wxString WxStringFromPath(const fs::path &path) {
#ifdef _WIN32
  return wxString(path.wstring());
#else
  return wxString::FromUTF8(path.string());
#endif
}

std::vector<std::string> SplitCSV(const std::string &s) {
  std::vector<std::string> result;
  std::stringstream ss(s);
  std::string item;
  while (std::getline(ss, item, ',')) {
    size_t start = item.find_first_not_of(" \t");
    size_t end = item.find_last_not_of(" \t");
    if (start != std::string::npos)
      result.push_back(item.substr(start, end - start + 1));
  }
  return result;
}

std::string JoinCSV(const std::vector<std::string> &items) {
  std::string out;
  for (size_t i = 0; i < items.size(); ++i) {
    if (i > 0)
      out += ',';
    out += items[i];
  }
  return out;
}

// Parses a trimmed string into a float and requires full consumption without range errors.
bool TryParseFloat(const std::string &text, float &out) {
  if (text.empty())
    return false;

  const auto first =
      std::find_if_not(text.begin(), text.end(), [](unsigned char c) {
        return std::isspace(c);
      });
  if (first == text.end())
    return false;
  const auto last =
      std::find_if_not(text.rbegin(), text.rend(), [](unsigned char c) {
        return std::isspace(c);
      }).base();
  std::string_view trimmed(&(*first), static_cast<size_t>(last - first));

  errno = 0;
  std::string trimmedText(trimmed);
  char *endPtr = nullptr;
  const double parsed = std::strtod(trimmedText.c_str(), &endPtr);
  if (endPtr == trimmedText.c_str() + trimmedText.size() && errno != ERANGE) {
    out = static_cast<float>(parsed);
    return true;
  }
  return false;
}

class TempDir {
public:
  explicit TempDir(const std::string &prefix) {
    auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
    std::error_code ec;
    const fs::path base = fs::temp_directory_path(ec);
    if (ec)
      return;
    path = base / (prefix + std::to_string(stamp));
    created = fs::create_directory(path, ec);
    if (ec)
      created = false;
  }

  ~TempDir() {
    if (!created)
      return;
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }

  bool Valid() const { return created; }
  const std::filesystem::path &Path() const { return path; }

private:
  std::filesystem::path path;
  bool created = false;
};

bool LooksLikeJsonFile(const std::string &path) {
  std::ifstream file(PathFromUtf8(path), std::ios::binary);
  if (!file.is_open())
    return false;
  std::uint64_t remaining = perastage::archive::ProjectLimits.retainedBytes;
  char ch = '\0';
  while (remaining && file.get(ch)) {
    --remaining;
    if (!std::isspace(static_cast<unsigned char>(ch)))
      return ch == '{' || ch == '[';
  }
  return false;
}

std::string ToLowerCopy(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(),
                 [](unsigned char c) { return std::tolower(c); });
  return text;
}

// Selects the ZIP compression method for a project archive entry.
int SelectZipCompressionMethod(const std::string &entryName, size_t payloadSize);

// Returns true when a ZIP entry name is a packaged layout image resource.
bool IsLayoutImageResourceEntry(const std::string &entryName) {
  return entryName.starts_with("resources/layout_images/");
}

// Rejects archive paths that could escape the project resource directory.
bool IsSafeArchiveRelativePath(const std::string &name) {
  return name.find('\\') == std::string::npos &&
         !perastage::archive::IsUnsafeNormalizedEntryPath(name);
}

bool ExtractCurrentZipEntry(perastage::archive::zip::BoundedZip &zip,
                            perastage::archive::zip::DiskHeadroom &disk,
                            const fs::path &root, const fs::path &path,
                            project_cache::FingerprintAccumulator *fingerprint = nullptr) {
  if (!perastage::archive::IsContainedExtractionPath(root, path)) return false;
  std::error_code error;
  fs::create_directories(path.parent_path(), error);
  if (error || fs::exists(path, error) || error) return false;
  std::ofstream out(path, std::ios::binary);
  return out && perastage::archive::zip::TransferFile(
      zip, out, disk, [&](const char *bytes, std::size_t count) {
        if (fingerprint) fingerprint->Update(bytes, count);
      });
}

// Writes one project resource payload to a ZIP entry with the selected compression method.
bool WriteZipBytes(wxZipOutputStream &zip, const std::string &entryName,
                   const std::vector<std::uint8_t> &bytes) {
  if (entryName.empty() || !IsSafeArchiveRelativePath(entryName))
    return false;
  auto *entry = new wxZipEntry();
  entry->SetName(wxString::FromUTF8(entryName.c_str()), wxPATH_UNIX);
  entry->SetMethod(SelectZipCompressionMethod(entryName, bytes.size()));
  if (!zip.PutNextEntry(entry))
    return false;
  if (!bytes.empty()) {
    zip.Write(bytes.data(), bytes.size());
    if (!zip.IsOk()) {
      zip.CloseEntry();
      return false;
    }
  }
  return zip.CloseEntry();
}

// Writes one owned payload to a temporary compatibility file.
bool WriteFileBytes(const fs::path &path,
                    const std::vector<std::uint8_t> &bytes) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out.is_open())
    return false;
  out.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
  return perastage::archive::zip::FinishOutput(out);
}

// Logs a project save failure with a consistent stage and optional entry name.
bool LogProjectSaveFailure(const std::string &stage, const std::string &message,
                           const std::string &entryName = {}) {
  std::ostringstream out;
  out << "Project save failed at " << stage << ": " << message;
  if (!entryName.empty())
    out << " (entry=" << entryName << ")";
  Logger::Instance().Log(Logger::Level::Error, out.str());
  return false;
}

// Patches packaged layout image paths in one in-memory configuration payload.
bool PatchProjectResourcePaths(std::vector<std::uint8_t> &configBytes,
                               const fs::path &resourceDir) {
  nlohmann::json config;
  try {
    config = nlohmann::json::parse(configBytes.begin(), configBytes.end());
  } catch (...) {
    return false;
  }
  if (!config.is_object())
    return false;

  auto layoutsIt = config.find("layouts_collection");
  if (layoutsIt == config.end() || !layoutsIt->is_string())
    return true;

  nlohmann::json layoutDoc;
  try {
    layoutDoc = nlohmann::json::parse(layoutsIt->get<std::string>());
  } catch (...) {
    return true;
  }

  bool changed = false;
  auto layoutsItDoc = layoutDoc.find("layouts");
  if (layoutsItDoc != layoutDoc.end() && layoutsItDoc->is_array()) {
    for (auto &layout : *layoutsItDoc) {
      auto imagesIt = layout.find("imageViews");
      if (imagesIt == layout.end() || !imagesIt->is_array())
        continue;
      for (auto &image : *imagesIt) {
        auto resourceIt = image.find("projectResource");
        if (resourceIt == image.end() || !resourceIt->is_string())
          continue;
        const std::string archivePath = resourceIt->get<std::string>();
        if (!IsSafeArchiveRelativePath(archivePath))
          continue;
        image["path"] = Utf8StringFromPath(resourceDir / fs::path(archivePath));
        changed = true;
      }
    }
  }

  if (changed) {
    config["layouts_collection"] = layoutDoc.dump();
    const std::string patched = config.dump(2);
    configBytes.assign(patched.begin(), patched.end());
  }
  return true;
}

// Chooses ZIP compression mode from entry extension and payload size heuristics.
int SelectZipCompressionMethod(const std::string &entryName, size_t payloadSize) {
  const std::string ext = fs::path(ToLowerCopy(entryName)).extension().string();
  if (ext == ".mvr" || ext == ".gdtf" || ext == ".png" || ext == ".jpg" ||
      ext == ".jpeg" || ext == ".zip" || ext == ".gz" || ext == ".7z" ||
      ext == ".pdf")
    return wxZIP_METHOD_STORE;
  if (payloadSize < 96)
    return wxZIP_METHOD_STORE;
  return wxZIP_METHOD_DEFLATE;
}
} // namespace

void UserPreferencesStore::SetValue(const std::string &key,
                                    const std::string &value) {
  std::string newValue = value;

  auto var = variables.find(key);
  if (var != variables.end() && var->second.type == "float") {
    float parsed = 0.0f;
    if (TryParseFloat(value, parsed)) {
      parsed = std::clamp(parsed, var->second.minValue, var->second.maxValue);
      var->second.value = parsed;
      newValue = std::to_string(parsed);
    }
  }

  configData[key] = newValue;
}

std::optional<std::string>
UserPreferencesStore::GetValue(const std::string &key) const {
  auto it = configData.find(key);
  if (it != configData.end())
    return it->second;
  return std::nullopt;
}

bool UserPreferencesStore::HasKey(const std::string &key) const {
  return configData.find(key) != configData.end();
}

void UserPreferencesStore::RemoveKey(const std::string &key) {
  configData.erase(key);
}

void UserPreferencesStore::ClearValues() { configData.clear(); }

void UserPreferencesStore::RegisterVariable(const std::string &name,
                                            const std::string &type,
                                            float defVal, float minVal,
                                            float maxVal,
                                            std::vector<std::string> legacyNames) {
  VariableInfo info;
  info.type = type;
  info.defaultValue = defVal;
  info.value = defVal;
  info.minValue = minVal;
  info.maxValue = maxVal;
  info.legacyNames = std::move(legacyNames);
  variables[name] = info;
}

float UserPreferencesStore::GetFloat(const std::string &name) const {
  auto it = variables.find(name);
  float defVal = 0.0f;
  if (it != variables.end())
    defVal = it->second.defaultValue;

  auto valStr = GetValue(name);
  if (valStr) {
    float parsed = 0.0f;
    if (TryParseFloat(*valStr, parsed))
      return parsed;
    return defVal;
  }
  return defVal;
}

void UserPreferencesStore::SetFloat(const std::string &name, float v) {
  auto it = variables.find(name);
  if (it != variables.end()) {
    v = std::clamp(v, it->second.minValue, it->second.maxValue);
    it->second.value = v;
  }
  SetValue(name, std::to_string(v));
}

void UserPreferencesStore::ApplyDefaults() {
  for (const auto &[name, info] : variables) {
    float value = info.defaultValue;
    auto raw = GetValue(name);
    if (raw) {
      float parsed = 0.0f;
      if (TryParseFloat(*raw, parsed))
        value = std::clamp(parsed, info.minValue, info.maxValue);
    } else {
      for (const auto &legacy : info.legacyNames) {
        auto legacyRaw = GetValue(legacy);
        if (!legacyRaw)
          continue;
        float parsed = 0.0f;
        if (TryParseFloat(*legacyRaw, parsed)) {
          value = std::clamp(parsed, info.minValue, info.maxValue);
          break;
        }
      }
    }
    SetValue(name, std::to_string(value));
  }
}

void UserPreferencesStore::ApplyColumnDefaults() {
  if (!HasKey("fixture_print_columns"))
    SetValue("fixture_print_columns", "position,id,type");
  if (!HasKey("truss_print_columns"))
    SetValue("truss_print_columns", "position,type,length");
  if (!HasKey("support_print_columns"))
    SetValue("support_print_columns", "position,type,height");
  if (!HasKey("sceneobject_print_columns"))
    SetValue("sceneobject_print_columns", "position,name,type");
}

std::vector<std::string> UserPreferencesStore::GetFixturePrintColumns() const {
  auto val = GetValue("fixture_print_columns");
  if (val)
    return SplitCSV(*val);
  return {};
}

void UserPreferencesStore::SetFixturePrintColumns(
    const std::vector<std::string> &cols) {
  SetValue("fixture_print_columns", JoinCSV(cols));
}

std::vector<std::string> UserPreferencesStore::GetTrussPrintColumns() const {
  auto val = GetValue("truss_print_columns");
  if (val)
    return SplitCSV(*val);
  return {};
}

void UserPreferencesStore::SetTrussPrintColumns(
    const std::vector<std::string> &cols) {
  SetValue("truss_print_columns", JoinCSV(cols));
}

std::vector<std::string> UserPreferencesStore::GetSupportPrintColumns() const {
  auto val = GetValue("support_print_columns");
  if (val)
    return SplitCSV(*val);
  return {};
}

void UserPreferencesStore::SetSupportPrintColumns(
    const std::vector<std::string> &cols) {
  SetValue("support_print_columns", JoinCSV(cols));
}

std::vector<std::string>
UserPreferencesStore::GetSceneObjectPrintColumns() const {
  auto val = GetValue("sceneobject_print_columns");
  if (val)
    return SplitCSV(*val);
  return {};
}

void UserPreferencesStore::SetSceneObjectPrintColumns(
    const std::vector<std::string> &cols) {
  SetValue("sceneobject_print_columns", JoinCSV(cols));
}

bool UserPreferencesStore::LoadFromFile(const std::string &path) {
  std::ifstream file(PathFromUtf8(path), std::ios::binary);
  if (!file.is_open())
    return false;

  const std::vector<std::uint8_t> bytes{
      std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  return LoadFromBuffer(bytes);
}

// Parses configuration bytes through the same JSON application path as files.
bool UserPreferencesStore::LoadFromBuffer(
    const std::vector<std::uint8_t> &bytes) {
  const std::string text(bytes.begin(), bytes.end());
  std::istringstream file(text);

  nlohmann::json j;
  try {
    file >> j;
  } catch (...) {
    return false;
  }
  if (!j.is_object())
    return false;

  try {
    configData = j.get<std::unordered_map<std::string, std::string>>();
  } catch (...) {
    return false;
  }
  ApplyColumnDefaults();
  ApplyDefaults();
  return true;
}

// Saves the current preference key-value map to a JSON file on disk.
bool UserPreferencesStore::SaveToFile(const std::string &path) const {
  std::ofstream file(PathFromUtf8(path), std::ios::binary);
  if (!file.is_open())
    return false;

  return SaveToStream(file);
}

// Serializes the current preference key-value map as pretty JSON into a stream.
bool UserPreferencesStore::SaveToStream(std::ostream &out) const {
  nlohmann::json j(configData);
  out << j.dump(4);
  return out.good();
}

std::string UserPreferencesStore::GetUserConfigFile() {
  // Builds the user preferences file path and falls back to a temp directory when needed.
  std::filesystem::path p = AppPaths::GetUserDataDir();
  std::error_code ec;
  std::filesystem::create_directories(p, ec);
  if (ec) {
    ec.clear();
    p = AppPaths::GetUserDataTempFallbackDir();
    std::filesystem::create_directories(p, ec);
    if (ec)
      return {};
  }
  p /= "user_config.json";
  return Utf8StringFromPath(p);
}

bool UserPreferencesStore::LoadUserConfig() {
  return LoadFromFile(GetUserConfigFile());
}

bool UserPreferencesStore::SaveUserConfig() const {
  try {
    return user_preferences::SaveAtomically(PathFromUtf8(GetUserConfigFile()),
        [this](std::ostream &out) { return SaveToStream(out); });
  } catch (const nlohmann::json::exception &) {
    return false;
  }
}


const std::vector<std::string> &SelectionState::GetSelectedFixtures() const {
  return selectedFixtures;
}

void SelectionState::SetSelectedFixtures(const std::vector<std::string> &uuids) {
  selectedFixtures = orderedSelection.ReconcileOrdered(MvrNodeType::Fixture, uuids);
}

const std::vector<std::string> &SelectionState::GetSelectedTrusses() const {
  return selectedTrusses;
}

void SelectionState::SetSelectedTrusses(const std::vector<std::string> &uuids) {
  selectedTrusses = orderedSelection.ReconcileOrdered(MvrNodeType::Truss, uuids);
}

const std::vector<std::string> &SelectionState::GetSelectedSupports() const {
  return selectedSupports;
}

void SelectionState::SetSelectedSupports(const std::vector<std::string> &uuids) {
  selectedSupports = orderedSelection.ReconcileOrdered(MvrNodeType::Support, uuids);
}

const std::vector<std::string> &SelectionState::GetSelectedSceneObjects() const {
  return selectedSceneObjects;
}

void SelectionState::SetSelectedSceneObjects(
    const std::vector<std::string> &uuids) {
  selectedSceneObjects = orderedSelection.ReconcileOrdered(MvrNodeType::SceneObject, uuids);
}

const std::vector<std::string> &SelectionState::GetSelectedGroupObjects() const {
  return selectedGroupObjects;
}

void SelectionState::SetSelectedGroupObjects(const std::vector<std::string> &uuids) {
  selectedGroupObjects = orderedSelection.ReconcileOrdered(MvrNodeType::GroupObject, uuids);
}

void SelectionState::Clear() {
  orderedSelection.Clear();
  selectedFixtures.clear();
  selectedTrusses.clear();
  selectedSupports.clear();
  selectedSceneObjects.clear();
  selectedGroupObjects.clear();
}

// A runtime gesture needs no copy of scene resources or project metadata.
void HistoryManager::PushSelectionUndo(const SelectionState &selection,
                                       const std::string &description) {
  Snapshot entry;
  entry.description = description;
  entry.selectionOnly = selection;
  undoStack.push_back(std::move(entry));
  if (undoStack.size() > maxHistory) undoStack.erase(undoStack.begin());
  redoStack.clear();
}

void HistoryManager::PushUndoState(
    const MvrScene &scene, const SelectionState &selection,
    const std::string &description,
    const std::optional<std::string> &layoutsCollection,
    const LayerVisibilityState *layerState,
    const std::optional<std::string> &fixtureLabelOverrides,
    const symbols::ProjectFixtureSymbolStore *fixtureSymbols,
    const layouts::LayoutImageResourceRegistry *layoutImageResources,
    const std::optional<std::string> &riggingExtraWeights,
    const SceneAccessPreferences &sceneAccess,
    const std::optional<std::string> &dimensions) {
  Snapshot snap{scene,
                selection.GetSelectedFixtures(),
                selection.GetSelectedTrusses(),
                selection.GetSelectedSupports(),
                selection.GetSelectedSceneObjects(),
                selection.GetSelectedGroupObjects(),
                description,
                layoutsCollection,
                fixtureLabelOverrides,
                layerState ? layerState->GetHiddenLayers() : std::unordered_set<std::string>{},
                layerState ? layerState->GetCurrentLayer() : std::string{},
                fixtureSymbols ? *fixtureSymbols : symbols::ProjectFixtureSymbolStore{},
                layoutImageResources ? std::optional(*layoutImageResources) : std::nullopt};
  snap.riggingExtraWeights = riggingExtraWeights;
  snap.sceneAccess = sceneAccess;
  snap.dimensions = dimensions;
  snap.selectionOrder = selection.GetOrderedSelection();
  undoStack.push_back(std::move(snap));
  if (undoStack.size() > maxHistory)
    undoStack.erase(undoStack.begin());
  redoStack.clear();
}

bool HistoryManager::CanUndo() const { return !undoStack.empty(); }

bool HistoryManager::CanRedo() const { return !redoStack.empty(); }

std::string HistoryManager::Undo(
    MvrScene &scene, SelectionState &selection,
    std::optional<std::string> *layoutsCollection,
    LayerVisibilityState *layerState,
    std::optional<std::string> *fixtureLabelOverrides,
    symbols::ProjectFixtureSymbolStore *fixtureSymbols,
    layouts::LayoutImageResourceRegistry *layoutImageResources,
    std::optional<std::string> *riggingExtraWeights, SceneAccessPreferences *sceneAccess,
    std::optional<std::string> *dimensions) {
  return RestoreSnapshot(undoStack, redoStack, scene, selection, layoutsCollection, layerState, fixtureLabelOverrides,
                        fixtureSymbols, layoutImageResources, riggingExtraWeights, sceneAccess, dimensions);
}

std::string HistoryManager::Redo(
    MvrScene &scene, SelectionState &selection,
    std::optional<std::string> *layoutsCollection,
    LayerVisibilityState *layerState,
    std::optional<std::string> *fixtureLabelOverrides,
    symbols::ProjectFixtureSymbolStore *fixtureSymbols,
    layouts::LayoutImageResourceRegistry *layoutImageResources,
    std::optional<std::string> *riggingExtraWeights, SceneAccessPreferences *sceneAccess,
    std::optional<std::string> *dimensions) {
  return RestoreSnapshot(redoStack, undoStack, scene, selection, layoutsCollection, layerState, fixtureLabelOverrides,
                        fixtureSymbols, layoutImageResources, riggingExtraWeights, sceneAccess, dimensions);
}

std::string HistoryManager::RestoreSnapshot(
    std::vector<Snapshot> &from, std::vector<Snapshot> &to,
    MvrScene &scene, SelectionState &selection,
    std::optional<std::string> *layoutsCollection,
    LayerVisibilityState *layerState,
    std::optional<std::string> *fixtureLabelOverrides,
    symbols::ProjectFixtureSymbolStore *fixtureSymbols,
    layouts::LayoutImageResourceRegistry *layoutImageResources,
    std::optional<std::string> *riggingExtraWeights, SceneAccessPreferences *sceneAccess,
    std::optional<std::string> *dimensions) {
  if (from.empty())
    return {};
  if (from.back().selectionOnly) {
    auto entry = std::move(from.back());
    from.pop_back();
    std::swap(selection, *entry.selectionOnly);
    to.push_back(std::move(entry));
    return to.back().description;
  }
  const Snapshot snap = from.back();
  to.push_back({scene,
                       selection.GetSelectedFixtures(),
                       selection.GetSelectedTrusses(),
                       selection.GetSelectedSupports(),
                       selection.GetSelectedSceneObjects(),
                       selection.GetSelectedGroupObjects(),
                       snap.description,
                       layoutsCollection ? *layoutsCollection : snap.layoutsCollection,
                       fixtureLabelOverrides ? *fixtureLabelOverrides
                                             : snap.fixtureLabelOverrides,
                       layerState ? layerState->GetHiddenLayers() : std::unordered_set<std::string>{},
                       layerState ? layerState->GetCurrentLayer() : std::string{},
                       fixtureSymbols ? *fixtureSymbols : symbols::ProjectFixtureSymbolStore{},
                       layoutImageResources ? std::optional(*layoutImageResources)
                                            : snap.layoutImageResources});
  to.back().riggingExtraWeights = riggingExtraWeights ? *riggingExtraWeights : snap.riggingExtraWeights;
  to.back().dimensions = dimensions ? *dimensions : snap.dimensions;
  if (dimensions) *dimensions = snap.dimensions;
  to.back().selectionOrder = selection.GetOrderedSelection();
  to.back().sceneAccess = sceneAccess ? *sceneAccess : snap.sceneAccess;
  to.back().sceneAccess.restoreFixtureTypeVisibility =
      snap.sceneAccess.restoreFixtureTypeVisibility;
  scene = snap.scene;
  if (layoutImageResources && snap.layoutImageResources)
    *layoutImageResources = *snap.layoutImageResources;
  if (fixtureSymbols)
    *fixtureSymbols = snap.fixtureSymbols;
  if (layoutsCollection)
    *layoutsCollection = snap.layoutsCollection;
  if (fixtureLabelOverrides)
    *fixtureLabelOverrides = snap.fixtureLabelOverrides;
  if (riggingExtraWeights)
    *riggingExtraWeights = snap.riggingExtraWeights;
  if (sceneAccess)
    *sceneAccess = snap.sceneAccess;
  selection.SetSelectedFixtures(snap.selFixtures);
  selection.SetSelectedTrusses(snap.selTrusses);
  selection.SetSelectedSupports(snap.selSupports);
  selection.SetSelectedSceneObjects(snap.selSceneObjects);
  selection.SetSelectedGroupObjects(snap.selGroupObjects);
  selection.RestoreOrderedSelection(snap.selectionOrder);
  if (layerState) {
    layerState->SetHiddenLayers(snap.hiddenLayers);
    if (!snap.currentLayer.empty())
      layerState->SetCurrentLayer(snap.currentLayer);
  }
  from.pop_back();
  return snap.description;
}

void HistoryManager::ClearHistory() {
  undoStack.clear();
  redoStack.clear();
}

std::unordered_set<std::string> LayerVisibilityState::GetHiddenLayers() const {
  return hiddenLayers;
}

void LayerVisibilityState::SetHiddenLayers(
    const std::unordered_set<std::string> &layers) {
  hiddenLayers = layers;
}

bool LayerVisibilityState::IsLayerVisible(const std::string &layer) const {
  std::string name = layer.empty() ? DEFAULT_LAYER_NAME : layer;
  return hiddenLayers.find(name) == hiddenLayers.end();
}

void LayerVisibilityState::SetLayerColor(MvrScene &scene, const std::string &layer,
                                         const std::string &color) {
  const auto uuid = layerdomain::ResolveLayerReference(scene, layer);
  if (auto it = scene.layers.find(uuid); it != scene.layers.end())
    it->second.color = color;
}

std::optional<std::string>
LayerVisibilityState::GetLayerColor(const MvrScene &scene,
                                    const std::string &layer) const {
  const auto uuid = layerdomain::ResolveLayerReference(scene, layer);
  const auto *resolved = layerdomain::FindLayer(scene, uuid);
  return resolved && !resolved->color.empty()
             ? std::optional<std::string>(resolved->color) : std::nullopt;
}

std::vector<std::string>
LayerVisibilityState::GetLayerNames(const MvrScene &scene) const {
  MvrScene snapshot = scene;
  layerdomain::MigrateLayerMembership(snapshot);
  layerdomain::EnsureDefaultLayer(snapshot);
  std::set<std::string> names;
  for (const auto &[uuid, layer] : snapshot.layers)
    names.insert(layerdomain::PresentationName(snapshot, uuid));
  return {names.begin(), names.end()};
}

const std::string &LayerVisibilityState::GetCurrentLayer() const {
  return currentLayer;
}

void LayerVisibilityState::SetCurrentLayer(const std::string &name) {
  if (name.empty())
    currentLayer = DEFAULT_LAYER_NAME;
  else
    currentLayer = name;
}

// Removes the resource extraction directory owned by this project session.
ProjectSession::~ProjectSession() { ClearExtractedResourceDirectory(); }

// Deletes any previously extracted packaged resources for this session.
void ProjectSession::ClearExtractedResourceDirectory() {
  if (extractedResourceDirectory.empty())
    return;
  std::error_code ec;
  fs::remove_all(PathFromUtf8(extractedResourceDirectory), ec);
  extractedResourceDirectory.clear();
}

// Creates a persistent temporary directory for resources extracted from a project package.
bool ProjectSession::CreateExtractedResourceDirectory() {
  ClearExtractedResourceDirectory();
  auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
  std::error_code ec;
  const fs::path base = fs::temp_directory_path(ec);
  if (ec)
    return false;
  const fs::path path = base / ("psp_resources_" + std::to_string(stamp));
  if (!fs::create_directories(path, ec) || ec)
    return false;
  extractedResourceDirectory = Utf8StringFromPath(path);
  return true;
}

MvrScene &ProjectSession::GetScene() { return scene; }

const MvrScene &ProjectSession::GetScene() const { return scene; }

// Saves a project package by serializing config and scene directly into ZIP entries.
bool ProjectSession::SaveProject(
    const std::string &path, const SaveConfigToBufferFn &saveConfigToBuffer,
    const SaveSceneToBufferFn &saveSceneToBuffer) const {
  return SaveProject(path, saveConfigToBuffer, saveSceneToBuffer,
                     CollectArchiveResourcesFromSceneFn{});
}

// Saves a project package with additional resource entries supplied by the caller.
bool ProjectSession::SaveProject(
    const std::string &path, const SaveConfigToBufferFn &saveConfigToBuffer,
    const SaveSceneToBufferFn &saveSceneToBuffer,
    const CollectArchiveResourcesFn &collectResources) const {
  CollectArchiveResourcesFromSceneFn adapter;
  if (collectResources) {
    adapter = [collectResources](const std::vector<std::uint8_t> &,
                                 std::vector<ArchiveResource> &resources,
                                 std::string &) {
      try {
        resources = collectResources();
      } catch (const std::exception &error) {
        Logger::Instance().Log(Logger::Level::Warn,
                               std::string("Optional project resources skipped: ") +
                                   error.what());
        resources.clear();
      } catch (...) {
        Logger::Instance().Log(Logger::Level::Warn,
                               "Optional project resources skipped: unknown error");
        resources.clear();
      }
      return true;
    };
  }
  return SaveProject(path, saveConfigToBuffer, saveSceneToBuffer, adapter);
}

// Saves a project package with resources transactionally derived from scene.mvr bytes.
bool ProjectSession::SaveProject(
    const std::string &path, const SaveConfigToBufferFn &saveConfigToBuffer,
    const SaveSceneToBufferFn &saveSceneToBuffer,
    const CollectArchiveResourcesFromSceneFn &collectResources, bool recovery) const {
  const std::string configEntryName(recovery ? project_recovery::kConfigEntry : "config.json");
  const std::string sceneEntryName(recovery ? project_recovery::kSceneEntry : "scene.mvr");
  lastSaveFailure = {};
  const auto fail = [this](const std::string &stage, const std::string &detail,
                          const std::string &entry = {},
                          ProjectSaveFailureKind overrideKind = ProjectSaveFailureKind::None) {
    auto kind = ProjectSaveFailureKind::ArchiveIo;
    if (stage == "SerializeConfig" || stage == "SerializeScene" || stage == "ValidateCallbacks")
      kind = ProjectSaveFailureKind::Serialization;
    else if (stage == "CollectRequiredSymbols" || stage == "CollectRequiredResources" ||
             stage == "WriteRequiredResource")
      kind = ProjectSaveFailureKind::Resource;
    if (overrideKind != ProjectSaveFailureKind::None) kind = overrideKind;
    lastSaveFailure = {kind, stage, detail, entry};
    return LogProjectSaveFailure(stage, detail, entry);
  };
  const auto serialize = [&](const auto &callback, auto &bytes, const std::string &stage) {
    try {
      if (callback(bytes)) return true;
      return fail(stage, "Project data serialization failed.");
    } catch (const std::exception &error) {
      return fail(stage, error.what());
    } catch (...) {
      return fail(stage, "Unknown exception during serialization.");
    }
  };
  if (!saveConfigToBuffer || !saveSceneToBuffer)
    return fail("ValidateCallbacks",
                "missing config or scene serializer");

  const auto stageStart = std::chrono::steady_clock::now();
  const fs::path targetPath = PathFromUtf8(path);
  auto tempPath = targetPath;
  tempPath += ".tmp-" + GenerateUuid();
  struct TempArchiveCleanup {
    fs::path path;
    bool keep = false;
    ~TempArchiveCleanup() {
      if (!keep) {
        std::error_code ec;
        fs::remove(path, ec);
      }
    }
  } tempCleanup{tempPath, false};
  auto output = [&] {
    // Core returns this failure; the caller presents it after closing its busy UI.
    wxLogNull suppressFileOpenDialog;
    return std::make_unique<wxFileOutputStream>(WxStringFromPath(tempPath));
  }();
  auto &out = *output;
  if (!out.IsOk())
    return fail("OpenOutput", "could not open temporary project archive",
                                 Utf8StringFromPath(tempPath));
  wxZipOutputStream zip(out);

  project_save::Timings phases;
  project_save::Timings::Report(project_save::Stage::Config);
  const auto configStart = std::chrono::steady_clock::now();
  std::vector<uint8_t> configBytes;
  if (!serialize(saveConfigToBuffer, configBytes, "SerializeConfig"))
    return false;
  if (configBytes.empty())
    return fail("SerializeConfig", "config.json payload is empty");
  if (!WriteZipBytes(zip, configEntryName, configBytes))
    return fail("WriteConfigEntry", "could not write ZIP entry", configEntryName);
  const auto configEnd = std::chrono::steady_clock::now();

  project_save::Timings::Report(project_save::Stage::Prepare);
  const auto sceneStart = std::chrono::steady_clock::now();
  std::vector<uint8_t> sceneBytes;
  if (!serialize(saveSceneToBuffer, sceneBytes, "SerializeScene"))
    return false;
  if (sceneBytes.empty())
    return fail("SerializeScene", "scene.mvr payload is empty");
  project_save::Timings::Report(project_save::Stage::Write);
  if (!WriteZipBytes(zip, sceneEntryName, sceneBytes))
    return fail("WriteSceneEntry", "could not write ZIP entry", sceneEntryName);
  const auto sceneEnd = std::chrono::steady_clock::now();

  const auto resourcesStart = std::chrono::steady_clock::now();
  project_save::Timings::Report(project_save::Stage::Resources);
  std::vector<ArchiveResource> resourceEntries;
  std::string symbolError;
  if (!fixtureSymbols.CollectArchiveResources(scene, resourceEntries, symbolError, recovery))
    return fail("CollectRequiredSymbols", symbolError);
  if (collectResources) {
    std::string resourceError;
    try {
      std::vector<ArchiveResource> additionalResources;
      if (!collectResources(sceneBytes, additionalResources, resourceError)) {
        return fail(
            "CollectRequiredResources",
            resourceError.empty() ? "transactional resource collection failed"
                                  : resourceError);
      }
      resourceEntries.insert(resourceEntries.end(),
                             std::make_move_iterator(additionalResources.begin()),
                             std::make_move_iterator(additionalResources.end()));
    } catch (const std::exception &e) {
      return fail("CollectRequiredResources", e.what());
    } catch (...) {
      return fail("CollectRequiredResources", "unknown error");
    }
  }
  std::unordered_set<std::string> writtenResourceNames = {
      configEntryName, sceneEntryName};
  project_archive::RequiredEntries required{{configEntryName, &configBytes}, {sceneEntryName, &sceneBytes}};
  std::size_t written = 0;
  for (const auto &resource : resourceEntries) {
    project_save::Timings::Report(project_save::Stage::Write, written++, resourceEntries.size());
    const std::string resourceIdentity = ToLowerCopy(resource.entryName);
    if (!writtenResourceNames.insert(resourceIdentity).second) {
      if (resource.required) {
        return fail("WriteRequiredResource",
                    "transactional resource path is duplicated",
                                     resource.entryName);
      }
      Logger::Instance().Log(Logger::Level::Warn,
                             "Skipping duplicate optional project resource '" +
                                 resource.entryName + "'.");
      continue;
    }
    if (!WriteZipBytes(zip, resource.entryName, resource.bytes)) {
      if (resource.required) {
        return fail("WriteRequiredResource", "could not write transactional resource",
                    resource.entryName, zip.IsOk() ? ProjectSaveFailureKind::Resource
                                                   : ProjectSaveFailureKind::ArchiveIo);
      }
      Logger::Instance().Log(Logger::Level::Warn,
                             "Skipping optional project resource '" +
                                 resource.entryName + "' because it could not be written.");
    } else {
      symbols::diagnostics::Count(symbols::diagnostics::Operation::ResourceWrite);
      if (resource.required)
        required.emplace(resource.entryName, &resource.bytes);
    }
  }
  project_save::Timings::Report(project_save::Stage::Write, written, resourceEntries.size());
  const auto resourcesEnd = std::chrono::steady_clock::now();

  project_save::Timings::Report(project_save::Stage::Finalize);
  const auto finalizeStart = std::chrono::steady_clock::now();
  if (!zip.Close())
    return fail("FinalizeArchive", "could not close project ZIP",
                                 Utf8StringFromPath(tempPath));
  if (!out.Close())
    return fail("FinalizeArchive", "could not flush and close project archive", Utf8StringFromPath(tempPath));
  if (!project_archive::Verify(tempPath, std::move(required)))
    return fail("VerifyArchive", "staged project archive could not be read back", Utf8StringFromPath(tempPath));
  std::string publicationError;
  if (!project_archive::Publish(tempPath, targetPath, publicationError))
    return fail("FinalizeArchive", publicationError, Utf8StringFromPath(targetPath));
  tempCleanup.keep = true;
  const auto finalizeEnd = std::chrono::steady_clock::now();
  std::error_code sizeError;
  const std::uintmax_t archiveBytes = fs::file_size(targetPath, sizeError);

  auto elapsedMs = [](const auto &start, const auto &end) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(end - start)
        .count();
  };
  std::ostringstream timing;
  timing << "ProjectSession::SaveProject timings [ms] config="
         << elapsedMs(configStart, configEnd)
         << ", scene=" << elapsedMs(sceneStart, sceneEnd)
         << ", resources=" << elapsedMs(resourcesStart, resourcesEnd)
         << ", finalize=" << elapsedMs(finalizeStart, finalizeEnd)
         << ", total=" << elapsedMs(stageStart, finalizeEnd)
         << " | sizes [bytes] config=" << configBytes.size()
         << ", scene=" << sceneBytes.size()
         << ", resources=" << resourceEntries.size()
         << ", archive=" << archiveBytes << " | phases [ms]" << phases.Summary();
  Logger::Instance().Log(Logger::Level::Info, timing.str());

  return true;
}

// Saves a project package using legacy file-path callbacks for backward compatibility.
bool ProjectSession::SaveProject(const std::string &path,
                                 const SaveConfigFn &saveConfig,
                                 const SaveSceneFn &saveScene) const {
  if (!saveConfig || !saveScene)
    return false;

  TempDir tempDir("psp_");
  if (!tempDir.Valid())
    return false;

  return SaveProject(
      path,
      [&](std::vector<uint8_t> &out) {
        const fs::path configPath = tempDir.Path() / "config.json";
        if (!saveConfig(configPath.string()))
          return false;
        std::ifstream in(configPath, std::ios::binary);
        if (!in.is_open())
          return false;
        out.assign(std::istreambuf_iterator<char>(in),
                   std::istreambuf_iterator<char>());
        return in.good() || in.eof();
      },
      [&](std::vector<uint8_t> &out) {
        const fs::path scenePath = tempDir.Path() / "scene.mvr";
        if (!saveScene(scenePath.string()))
          return false;
        std::ifstream in(scenePath, std::ios::binary);
        if (!in.is_open())
          return false;
        out.assign(std::istreambuf_iterator<char>(in),
                   std::istreambuf_iterator<char>());
        return in.good() || in.eof();
      });
}

// Adapts legacy path callbacks to the typed project payload loader.
bool ProjectSession::LoadProject(const std::string &path,
                                 const LoadConfigFn &loadConfig,
                                 const LoadSceneFn &loadScene,
                                 const LoadProgressFn &progress) {
  if (!loadConfig || !loadScene)
    return false;
  if (LooksLikeJsonFile(path)) {
    std::error_code error;
    const auto bytes = fs::file_size(PathFromUtf8(path), error);
    return !error && bytes <= perastage::archive::ProjectLimits.retainedBytes && loadConfig(path);
  }
  TempDir adapterDir("psp_legacy_");
  if (!adapterDir.Valid())
    return false;
  return LoadProject(
      path,
      [&](const ProjectConfigPayload &payload) {
        const fs::path out = adapterDir.Path() / "config.json";
        if (!WriteFileBytes(out, payload.bytes))
          return false;
        return loadConfig(out.string());
      },
      [&](const ProjectScenePayload &payload) {
        if (!payload.spillPath.empty())
          return loadScene(payload.spillPath);
        const fs::path out = adapterDir.Path() / "scene.mvr";
        if (!WriteFileBytes(out, payload.bytes))
          return false;
        return loadScene(out.string());
      },
      progress);
}

// Restores a project through bounded, explicitly owned configuration and scene payloads.
bool ProjectSession::LoadProject(const std::string &path,
                                 const LoadConfigPayloadFn &loadConfig,
                                 const LoadScenePayloadFn &loadScene,
                                 const LoadProgressFn &progress,
                                 size_t sceneMemoryLimitBytes,
                                 perastage::archive::Limits archiveLimits) {
  using namespace perastage::archive;
  if (!loadConfig || !loadScene)
    return false;
  ProjectResourceLoadTransaction loadTransaction(
      extractedResourceDirectory, loadedArchiveResources,
      loadedCacheValidationContext, scene, fixtureSymbols);
  const auto finishLoad = [&loadTransaction](bool ok) {
    if (ok)
      loadTransaction.Commit();
    return ok;
  };
  std::vector<project_cache::NamedPayloadFingerprint>
      layoutResourceFingerprints;
  project_cache::FingerprintAccumulator scenePackageFingerprint;
  const auto archiveStartedAt = std::chrono::steady_clock::now();

  auto reportProgress = [&](const std::string &stage, int completed = 0,
                            int total = 0) {
    if (progress)
      progress(stage, completed, total);
  };

  reportProgress("Opening project package...");

  if (startupMetrics)
    ++startupMetrics->projectOpenAttempts;
  wxFileInputStream in(WxStringFromPath(PathFromUtf8(path)));
  if (!in.IsOk())
    return false;
  if (startupMetrics)
    ++startupMetrics->projectOpenSuccesses;
  unsigned char signature[2] = {};
  in.Read(signature, sizeof(signature));
  const bool isZip = in.LastRead() == sizeof(signature) &&
                     signature[0] == 'P' && signature[1] == 'K';
  in.SeekI(0);
  if (!isZip) {
    if (LooksLikeJsonFile(path)) {
      std::ifstream configIn(PathFromUtf8(path), std::ios::binary);
      if (!configIn.is_open())
        return false;
      ProjectConfigPayload payload;
      payload.logicalName = fs::path(path).filename().string();
      std::array<char, 8192> buffer;
      while (configIn.read(buffer.data(), buffer.size()) || configIn.gcount()) {
        const auto count = static_cast<std::size_t>(configIn.gcount());
        if (count > archiveLimits.retainedBytes - payload.bytes.size()) return false;
        payload.bytes.insert(payload.bytes.end(), buffer.data(), buffer.data() + count);
      }
      if (!configIn.eof() || configIn.bad()) return false;
      const bool loaded = loadConfig(payload);
      if (loaded)
        fixtureSymbols.Clear();
      return finishLoad(loaded);
    }
    return false;
  }

  if (startupMetrics) {
    ++startupMetrics->archiveTraversals;
  }
  zip::BoundedZip reader(in, archiveLimits);

  TempDir tempDir("psp_");
  if (!tempDir.Valid())
    return false;
  if (!CreateExtractedResourceDirectory())
    return false;
  const fs::path resourceDir = PathFromUtf8(extractedResourceDirectory);

  zip::DiskHeadroom disk(resourceDir);
  zip::DiskHeadroom spillDisk(tempDir.Path());
  ProjectConfigPayload configPayload;
  ProjectScenePayload scenePayload;
  bool hasMvrSceneXml = false;
  int extractedRelevantEntries = 0;
  size_t transferredCacheBytes = 0;
  size_t transferredSymbolBytes = 0;

  while (auto entry = reader.Next()) {
    if (entry->IsDir())
      continue;
    const auto entryName = entry->GetName(wxPATH_UNIX).ToStdString(wxConvUTF8);
    const auto failEntry = [&] {
      const auto status = reader.Good() ? zip::TransferStatus::WriteError : reader.Status();
      Logger::Instance().Log(Logger::Level::Error, entryName + ": " + zip::TransferMessage(status));
      return false;
    };
    const auto readBytes = [&](std::vector<std::uint8_t> &bytes, std::uint64_t cap) {
      return reader.Read([&](const char *data, std::size_t count) {
        bytes.insert(bytes.end(), data, data + count);
        return true;
      }, cap);
    };
    const auto baseName = ToLowerCopy(entryName.substr(entryName.find_last_of('/') + 1));
    const bool recoveryScene = entryName == project_recovery::kSceneEntry;
    const bool projectConfig = baseName == "config.json" || entryName == project_recovery::kConfigEntry;
    if (!projectConfig && baseName != "scene.mvr" && !recoveryScene) {
      if (entryName.starts_with(project_recovery::kAssetRoot)) {
        const auto relative = entryName.substr(project_recovery::kAssetRoot.size());
        if (!IsSafeArchiveRelativePath(relative)) return failEntry();
        const auto asset = resourceDir / "recovery" / "assets" / PathFromUtf8(relative);
        if (!ExtractCurrentZipEntry(reader, disk, resourceDir, asset))
          return failEntry();
      }
      if (baseName == "generalscenedescription.xml")
        hasMvrSceneXml = true;
      if (IsLayoutImageResourceEntry(entryName)) {
        if (!IsSafeArchiveRelativePath(entryName)) return failEntry();
        project_cache::FingerprintAccumulator resourceFingerprint;
        if (!ExtractCurrentZipEntry(reader, disk, resourceDir,
                                    resourceDir / PathFromUtf8(entryName), &resourceFingerprint))
          return failEntry();
        layoutResourceFingerprints.push_back(
            {fs::path(entryName).generic_string(),
             resourceFingerprint.Finish()});
      } else if (entryName.starts_with(symbols::kProjectFixtureSymbolResourceRoot)) {
        if (!IsSafeArchiveRelativePath(entryName))
          return false;
        constexpr std::size_t maxEntry = 16 * MiB;
        constexpr std::size_t maxSymbols = 128 * MiB;
        std::vector<std::uint8_t> bytes;
        if (!readBytes(bytes, std::min(maxEntry, maxSymbols - transferredSymbolBytes)))
          return failEntry();
        transferredSymbolBytes += bytes.size();
        loadedArchiveResources.push_back({entryName, std::move(bytes), true});
      } else if (entryName.starts_with("resources/layout_view_cache/") &&
                 IsSafeArchiveRelativePath(entryName)) {
        constexpr std::size_t maxEntry = 8 * MiB;
        constexpr std::size_t maxCache = 24 * MiB;
        std::vector<std::uint8_t> bytes;
        const bool cacheRead = [&] {
          wxLogNull discardOptionalCacheDiagnostics;
          const auto cap = std::min<std::uint64_t>(
              {maxEntry, maxCache - transferredCacheBytes, reader.Remaining()});
          const auto size = entry->GetSize();
          if (size >= 0 && static_cast<std::uint64_t>(size) > cap) return false;
          return readBytes(bytes, cap);
        }();
        if (cacheRead) {
          transferredCacheBytes += bytes.size();
          loadedArchiveResources.push_back({entryName, std::move(bytes)});
          if (startupMetrics) {
            ++startupMetrics->cacheEntriesTransferred;
            startupMetrics->cacheBytesTransferred +=
                loadedArchiveResources.back().bytes.size();
          }
        } else {
          if (!reader.Good() && !reader.IgnoreOptionalFailure()) return failEntry();
          if (startupMetrics) ++startupMetrics->cacheEntriesRejected;
        }
      }
      continue;
    }

    if (projectConfig) {
      if (!configPayload.logicalName.empty())
        return false;
      configPayload.logicalName = entryName == project_recovery::kConfigEntry
                                      ? entryName : "config.json";
      configPayload.resourceRoot = Utf8StringFromPath(resourceDir);
      if (!readBytes(configPayload.bytes, archiveLimits.retainedBytes))
        return failEntry();
    } else {
      if (!scenePayload.logicalName.empty())
        return false;
      scenePayload.logicalName = recoveryScene ? entryName : "scene.mvr";
      scenePayload.resourceRoot = Utf8StringFromPath(resourceDir);
      std::ofstream spill;
      const auto memoryLimit = std::min<std::uint64_t>(
          sceneMemoryLimitBytes, archiveLimits.retainedBytes);
      const bool complete = reader.Read([&](const char *data, std::size_t count) {
        if (!spill.is_open() && count > memoryLimit - scenePayload.bytes.size()) {
          const fs::path spillPath = tempDir.Path() / "scene.mvr";
          spill.open(spillPath, std::ios::binary | std::ios::trunc);
          if (!spill || !spillDisk.Reserve(scenePayload.bytes.size())) return false;
          if (!scenePayload.bytes.empty())
            spill.write(reinterpret_cast<const char *>(scenePayload.bytes.data()),
                        static_cast<std::streamsize>(scenePayload.bytes.size()));
          std::vector<std::uint8_t>{}.swap(scenePayload.bytes);
          scenePayload.spillPath = Utf8StringFromPath(spillPath);
        }
        if (spill.is_open()) {
          if (!spill || !spillDisk.Reserve(count)) return false;
          spill.write(data, static_cast<std::streamsize>(count));
          if (!spill) return false;
        } else {
          scenePayload.bytes.insert(scenePayload.bytes.end(), data, data + count);
        }
        if (startupMetrics) startupMetrics->sceneMvrBytes += count;
        scenePackageFingerprint.Update(data, count);
        return true;
      });
      const bool finalized = !spill.is_open() || zip::FinishOutput(spill);
      if (!complete || !finalized) return failEntry();
      if (startupMetrics) {
        if (scenePayload.IsMemoryBacked())
          ++startupMetrics->sceneMvrMemoryRestores;
        else {
          ++startupMetrics->sceneMvrTempFallbacks;
          ++startupMetrics->sceneMvrWrites;
          startupMetrics->sceneMvrTempBytesWritten += startupMetrics->sceneMvrBytes;
        }
      }
    }

    ++extractedRelevantEntries;
    reportProgress("Extracting project package...", extractedRelevantEntries,
                   2);
  }

  if (!reader.Good()) {
    Logger::Instance().Log(Logger::Level::Error, zip::TransferMessage(reader.Status()));
    return false;
  }
  if ((!configPayload.logicalName.empty() && configPayload.bytes.empty()) ||
      (!scenePayload.logicalName.empty() && scenePayload.bytes.empty() && scenePayload.spillPath.empty()))
    return false;

  if (!scenePayload.bytes.empty() || !scenePayload.spillPath.empty()) {
    loadedCacheValidationContext.scenePackageFingerprint =
        scenePackageFingerprint.Finish();
    loadedCacheValidationContext.scenePackageCovered = true;
  }
  if (configPayload.bytes.empty() && scenePayload.bytes.empty() &&
      scenePayload.spillPath.empty()) {
    if (hasMvrSceneXml) {
      ProjectScenePayload payload;
      payload.logicalName = fs::path(path).filename().string();
      payload.spillPath = path;
      const bool loaded = loadScene(payload);
      if (loaded)
        fixtureSymbols.Clear();
      return finishLoad(loaded);
    }
    return false;
  }

  symbols::ProjectFixtureSymbolStore restoredSymbols;
  std::string symbolLoadError;
  if (!restoredSymbols.LoadArchiveResources(loadedArchiveResources, symbolLoadError)) {
    Logger::Instance().Log(Logger::Level::Error, symbolLoadError);
    return false;
  }
  const bool recovery = scenePayload.logicalName == project_recovery::kSceneEntry;
  if (recovery != (configPayload.logicalName == project_recovery::kConfigEntry) ||
      (recovery && configPayload.bytes.empty()))
    return false;
  if (!configPayload.bytes.empty()) {
    const auto patchStartedAt = std::chrono::steady_clock::now();
    if (!PatchProjectResourcePaths(configPayload.bytes, resourceDir)) return false;
    if (startupMetrics)
      startupMetrics->projectConfigPatchMs =
          std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::steady_clock::now() - patchStartedAt).count();
  }
  bool ok = true;
  if (!scenePayload.bytes.empty() || !scenePayload.spillPath.empty()) {
    reportProgress("Importing project scene...");
    const auto mvrRestoreStartedAt = std::chrono::steady_clock::now();
    const bool sceneOk = loadScene(scenePayload);
    if (startupMetrics) {
      startupMetrics->mvrRestoreMs =
          std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::steady_clock::now() - mvrRestoreStartedAt)
              .count();
    }
    if (!sceneOk) {
      std::cerr << "ProjectSession::LoadProject failed while loading scene.mvr from extracted project package." << std::endl;
    }
    ok &= sceneOk;
  }
  if (!configPayload.bytes.empty()) {
    if (startupMetrics) ++startupMetrics->configMemoryLoads;
    reportProgress("Loading project configuration...");
    const bool configOk = loadConfig(configPayload);
    if (!configOk) {
      std::cerr << "ProjectSession::LoadProject failed while loading config.json from extracted project package." << std::endl;
    }
    ok &= configOk;
  }
  if (startupMetrics) {
    startupMetrics->projectArchiveLoadMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - archiveStartedAt)
            .count();
  }
  if (ok && !recovery && !restoredSymbols.RestoreFixtureBindings(scene, symbolLoadError)) {
    Logger::Instance().Log(Logger::Level::Error, symbolLoadError);
    return false;
  }
  if (ok) {
    if (!recovery && !restoredSymbols.AppendReferencedResourceFingerprints(
            scene, layoutResourceFingerprints, symbolLoadError,
            &loadedArchiveResources)) {
      Logger::Instance().Log(Logger::Level::Error, symbolLoadError);
      return false;
    }
    loadedCacheValidationContext.packagedLayoutResourceFingerprint =
        project_cache::AggregateNamedPayloadFingerprints(
            std::move(layoutResourceFingerprints));
    loadedCacheValidationContext.packagedLayoutResourcesCovered = !recovery;
    fixtureSymbols = std::move(restoredSymbols);
  }
  return finishLoad(ok);
}

// Returns optional project-owned resources captured during the primary archive traversal.
const std::vector<ProjectSession::ArchiveResource> &
ProjectSession::GetLoadedArchiveResources() const {
  return loadedArchiveResources;
}

// Returns package fingerprints captured during the primary project traversal.
const project_cache::ValidationContext &
ProjectSession::GetLoadedCacheValidationContext() const {
  return loadedCacheValidationContext;
}

// Attaches the application-owned startup measurement context to project loading.
void ProjectSession::SetStartupMetrics(
    std::shared_ptr<startup::Metrics> metrics) {
  startupMetrics = std::move(metrics);
}

bool ProjectSession::IsDirty() const { return revision != savedRevision; }

// Captures the project revision counters so rollback can preserve dirty state.
ProjectSession::DirtyState ProjectSession::CaptureDirtyState() const {
  return DirtyState{revision, savedRevision};
}

// Restores project revision counters after a cancelled or failed operation.
void ProjectSession::RestoreDirtyState(const DirtyState &state) {
  ++renderRevision;
  revision = state.revision;
  savedRevision = state.savedRevision;
}

void ProjectSession::Touch() { ++revision; ++renderRevision; }

// Presentation metadata has its own cache keys and does not change scene resources.
void ProjectSession::TouchPresentation() { ++revision; }

void ProjectSession::MarkSaved() { savedRevision = revision; }

void ProjectSession::ResetDirty() {
  ++renderRevision;
  revision = 0;
  savedRevision = 0;
}


// Deletion/project replacement never leaves stale alignment reference identities.
void SelectionState::Prune(const MvrScene &scene) {
  auto retain = [](auto values, const auto &table) {
    std::erase_if(values, [&](const std::string &uuid) { return !table.contains(uuid); });
    return values;
  };
  const auto fixtures = retain(selectedFixtures,scene.fixtures);
  const auto trusses = retain(selectedTrusses,scene.trusses);
  const auto supports = retain(selectedSupports,scene.supports);
  const auto objects = retain(selectedSceneObjects,scene.sceneObjects);
  const auto groups = retain(selectedGroupObjects,scene.groupObjects);
  if (fixtures != selectedFixtures) SetSelectedFixtures(fixtures);
  if (trusses != selectedTrusses) SetSelectedTrusses(trusses);
  if (supports != selectedSupports) SetSelectedSupports(supports);
  if (objects != selectedSceneObjects) SetSelectedSceneObjects(objects);
  if (groups != selectedGroupObjects) SetSelectedGroupObjects(groups);
}

// Restores runtime chronology while keeping authoritative typed membership.
void SelectionState::RestoreOrderedSelection(
    const std::vector<scene_grouping::SceneTransformTarget> &ordered) {
  orderedSelection.Replace(ordered);
  SetSelectedFixtures(selectedFixtures);
  SetSelectedTrusses(selectedTrusses);
  SetSelectedSupports(selectedSupports);
  SetSelectedSceneObjects(selectedSceneObjects);
  SetSelectedGroupObjects(selectedGroupObjects);
}
