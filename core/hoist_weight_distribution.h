#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "organization/position_identity.h"

namespace HoistWeightDistribution {

using perastage::organization::ByPosition;
using perastage::organization::PositionKey;

float RoundUpToNextFiveKg(float valueKg);
float RoundRiggingTotalForHangPosition(float totalWeightKg);

ByPosition<bool> UnresolvedLoadPositions(const MvrScene &scene);

ByPosition<bool>
BuildMissingWeightMapByHangPosition(const MvrScene &scene);

ByPosition<float>
BuildRoundedRiggingTotalByHangPosition(
    const MvrScene &scene,
    const ByPosition<float> &extraWeightKgByPosition = {},
    const ByPosition<bool> &blocked = {});

void ApplyForImportedSupports(MvrScene &scene,
                              const std::vector<std::string> &importedSupportUuids,
                              const ByPosition<float>
                                  &roundedRiggingTotalByPosition);

} // namespace HoistWeightDistribution
