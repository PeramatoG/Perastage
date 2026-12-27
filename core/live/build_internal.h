#pragma once
#include "json.hpp"
#include "live/scene_build.h"

namespace perastage::live::building {
using Json = nlohmann::json;
using namespace command::build;
Json Properties(const MvrScene &, const std::vector<ObjectReference> &);
Json Membership(const MvrScene &, const Json &);
Json Assets(const BuildSession &, const MvrScene &, const Json &);
} // namespace perastage::live::building
