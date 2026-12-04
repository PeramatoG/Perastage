// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "mvr_merge_analyzer.h"
#include "organization/scene_access.h"

namespace mvr {

// The active-project adapter takes the current policy explicitly. Standalone
// import and merge callers keep using the ordinary merge API.
struct ProjectMergeResult {
  MvrSceneMergeResult merge;
  std::optional<perastage::scene_access::Rejection> denied;
};

ProjectMergeResult ApplyProjectMerge(MvrScene &target, const MvrScene &incoming,
                                     const MvrMergeAnalysis &analysis,
                                     const perastage::scene_access::Flags &flags,
                                     const perastage::scene_access::Index &access);

} // namespace mvr
