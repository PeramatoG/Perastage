#pragma once
#include "layer_validation.h"
#include "organization/allocate_scene_uuid.h"
#include "utf8_utils.h"
#include <cctype>

namespace layerdomain {
constexpr size_t kMaxLayerNameBytes = 256;
// Trims ASCII and common Unicode whitespace without changing interior text.
inline std::string TrimLayerName(const std::string &name) {
  auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
  size_t first = 0;
  size_t last = name.size();
  while (first < last && isSpace(static_cast<unsigned char>(name[first])))
    ++first;
  while (last > first && isSpace(static_cast<unsigned char>(name[last - 1])))
    --last;
  return name.substr(first, last - first);
}

// Validates and normalizes a layer name for editable scene storage.
inline LayerResult NormalizeLayerName(const std::string &name, std::string &out) {
  if (!IsValidUtf8(name))
    return {LayerStatus::InvalidUtf8, "Layer name is not valid UTF-8"};
  out = TrimLayerName(name);
  if (out.empty())
    return {LayerStatus::ValidationFailure, "Layer name is empty"};
  if (out == "No Layer")
    return {LayerStatus::ValidationFailure, "Default layer is reserved"};
  if (out.size() > kMaxLayerNameBytes)
    return {LayerStatus::ValidationFailure, "Layer name is too long"};
  for (unsigned char c : out) {
    if (c < 0x20 || c == 0x7F)
      return {LayerStatus::ValidationFailure, "Layer name contains a control character"};
  }
  return {};
}

// Keep UI selection and history policy at the caller boundary.
template <typename Before>
LayerResult CreateInScene(MvrScene &scene, const std::string &name, Before before) {
  std::string normalized;
  auto result = NormalizeLayerName(name, normalized);
  if (result.status != LayerStatus::Success)
    return result;
  for (const auto &[id, layer] : scene.layers)
    if (layer.name == normalized)
      return {LayerStatus::DuplicateName, "Layer name already exists"};
  auto uuid = perastage::organization::AllocateSceneUuid(scene);
  if (uuid.empty())
    return {LayerStatus::InvalidUuid, "Could not generate a unique layer UUID"};
  before();
  scene.layers.emplace(uuid, Layer{uuid, normalized, {}, {}});
  result = {LayerStatus::Success, {}, uuid, normalized, {}};
  result.changes.layerStructureChanged = true;
  return result;
}
} // namespace layerdomain
