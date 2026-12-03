// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "organization/scene_access.h"

#include <string_view>

namespace perastage::scene_access {

inline constexpr char kProjectAccessKey[] = "scene_access";
enum class MetadataStatus { Ok, Malformed, Unsupported };
struct DecodedMetadata {
  MetadataStatus status = MetadataStatus::Ok;
  Flags flags;
};

// Layer hides remain in the existing view_hidden_layers project entry.
std::string EncodeProjectFlags(const Flags &flags);
DecodedMetadata DecodeProjectFlags(std::string_view metadata);

} // namespace perastage::scene_access
