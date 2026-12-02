#include "hoist_weight_distribution.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_set>

namespace HoistWeightDistribution {
namespace {
using namespace perastage::organization;
constexpr float kFiveKgStep = 5.0f;
constexpr float kSafetyMarginFactor = 0.05f;
constexpr float kCollinearTolerance = 0.001f;

using Point3 = std::array<float, 3>;

const std::vector<float> *GetLoadPercentagesForCount(size_t hoistCount) {
  static const std::unordered_map<size_t, std::vector<float>> kPercentages = {
      {2, {50.0f, 50.0f}},
      {3, {19.0f, 62.0f, 19.0f}},
      {4, {13.0f, 37.0f, 37.0f, 13.0f}},
      {5, {10.0f, 28.0f, 24.0f, 28.0f, 10.0f}},
      {6, {8.0f, 23.0f, 19.0f, 19.0f, 23.0f, 8.0f}},
      {7, {7.0f, 19.0f, 15.0f, 18.0f, 15.0f, 19.0f, 7.0f}},
      {8, {6.0f, 16.0f, 14.0f, 14.0f, 14.0f, 14.0f, 16.0f, 6.0f}},
  };
  auto it = kPercentages.find(hoistCount);
  return it == kPercentages.end() ? nullptr : &it->second;
}

Point3 ToPoint(const Support &support) {
  return {support.transform.o[0], support.transform.o[1], support.transform.o[2]};
}

Point3 Subtract(const Point3 &a, const Point3 &b) {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

float Norm(const Point3 &p) {
  return std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
}

Point3 Cross(const Point3 &a, const Point3 &b) {
  return {
      a[1] * b[2] - a[2] * b[1],
      a[2] * b[0] - a[0] * b[2],
      a[0] * b[1] - a[1] * b[0],
  };
}

float Dot(const Point3 &a, const Point3 &b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

bool AreSupportsCollinear(const std::vector<Support *> &supports) {
  if (supports.size() < 3)
    return true;

  const Point3 origin = ToPoint(*supports.front());
  Point3 direction = {0.0f, 0.0f, 0.0f};
  bool foundDirection = false;
  for (size_t i = 1; i < supports.size(); ++i) {
    direction = Subtract(ToPoint(*supports[i]), origin);
    if (Norm(direction) > kCollinearTolerance) {
      foundDirection = true;
      break;
    }
  }

  if (!foundDirection)
    return true;

  for (size_t i = 1; i < supports.size(); ++i) {
    const Point3 offset = Subtract(ToPoint(*supports[i]), origin);
    const Point3 cross = Cross(offset, direction);
    if (Norm(cross) > kCollinearTolerance)
      return false;
  }
  return true;
}

std::vector<Support *> GetSupportsByPosition(MvrScene &scene,
                                             const PositionIndex &positions,
                                             const PositionKey &position) {
  std::vector<Support *> supports;
  for (auto &[uuid, support] : scene.supports) {
    (void)uuid;
    if (positions.For(support) == position &&
        support.loadSource != "Manual")
      supports.push_back(&support);
  }
  return supports;
}

} // namespace

float RoundUpToNextFiveKg(float valueKg) {
  if (valueKg <= 0.0f)
    return 0.0f;
  return std::ceil(valueKg / kFiveKgStep) * kFiveKgStep;
}

float RoundRiggingTotalForHangPosition(float totalWeightKg) {
  if (totalWeightKg <= 0.0f)
    return 0.0f;
  const float withMargin = totalWeightKg + totalWeightKg * kSafetyMarginFactor;
  return RoundUpToNextFiveKg(withMargin);
}

ByPosition<bool> UnresolvedLoadPositions(const MvrScene &scene) {
  const PositionIndex positions(scene);
  ByPosition<bool> result;
  std::unordered_set<std::string> possibleNames;
  const auto collect = [&](const auto &objects) {
    for (const auto &[uuid, object] : objects) {
      const auto position = positions.For(object);
      if (!SafeForAutomaticLoads(position)) {
        result[position] = true;
        if (!object.positionName.empty())
          possibleNames.insert(object.positionName);
      }
    }
  };
  collect(scene.fixtures);
  collect(scene.trusses);
  collect(scene.supports);
  for (const auto &[uuid, name] : scene.positions)
    if (possibleNames.contains(name))
      result[{PositionState::Resolved, uuid}] = true;
  return result;
}

ByPosition<bool>
BuildMissingWeightMapByHangPosition(const MvrScene &scene) {
  ByPosition<bool> hasMissingWeightByPosition;
  const PositionIndex positions(scene);

  for (const auto &[uuid, fixture] : scene.fixtures) {
    (void)uuid;
    const auto pos = positions.For(fixture);
    if (fixture.weightKg <= 0.0f)
      hasMissingWeightByPosition[pos] = true;
    else
      hasMissingWeightByPosition.try_emplace(pos, false);
  }

  for (const auto &[uuid, truss] : scene.trusses) {
    (void)uuid;
    const auto pos = positions.For(truss);
    if (truss.weightKg <= 0.0f)
      hasMissingWeightByPosition[pos] = true;
    else
      hasMissingWeightByPosition.try_emplace(pos, false);
  }

  for (const auto &[uuid, support] : scene.supports) {
    (void)uuid;
    const auto pos = positions.For(support);
    if (support.weightKg <= 0.0f)
      hasMissingWeightByPosition[pos] = true;
    else
      hasMissingWeightByPosition.try_emplace(pos, false);
  }

  return hasMissingWeightByPosition;
}

ByPosition<float>
BuildRoundedRiggingTotalByHangPosition(
    const MvrScene &scene,
    const ByPosition<float> &extraWeightKgByPosition,
    const ByPosition<bool> &blocked) {
  ByPosition<float> roundedTotals;
  const PositionIndex positions(scene);
  auto accumulateWeight = [&](const PositionKey &position, float weightKg) {
    if (SafeForAutomaticLoads(position))
      roundedTotals[position] += weightKg;
  };

  for (const auto &[uuid, fixture] : scene.fixtures) {
    (void)uuid;
    accumulateWeight(positions.For(fixture), fixture.weightKg);
  }
  for (const auto &[uuid, truss] : scene.trusses) {
    (void)uuid;
    accumulateWeight(positions.For(truss), truss.weightKg);
  }
  for (const auto &[uuid, support] : scene.supports) {
    (void)uuid;
    accumulateWeight(positions.For(support), support.weightKg);
  }
  for (const auto &[positionName, extraWeightKg] : extraWeightKgByPosition) {
    accumulateWeight(positionName, extraWeightKg);
  }

  for (const auto &[position, excluded] : UnresolvedLoadPositions(scene))
    roundedTotals.erase(position);
  for (const auto &[position, excluded] : blocked)
    if (excluded)
      roundedTotals.erase(position);

  for (auto &[positionName, total] : roundedTotals)
    total = RoundRiggingTotalForHangPosition(total);

  return roundedTotals;
}

void ApplyForImportedSupports(MvrScene &scene,
                              const std::vector<std::string> &importedSupportUuids,
                              const ByPosition<float>
                                  &roundedRiggingTotalByPosition) {
  const PositionIndex positions(scene);
  std::unordered_set<PositionKey, PositionKeyHash> targetPositions;
  targetPositions.reserve(importedSupportUuids.size());

  for (const std::string &uuid : importedSupportUuids) {
    auto it = scene.supports.find(uuid);
    if (it == scene.supports.end())
      continue;
    if (const auto key = positions.For(it->second); SafeForAutomaticLoads(key))
      targetPositions.insert(key);
  }

  for (const auto &positionName : targetPositions) {
    std::vector<Support *> supports = GetSupportsByPosition(scene, positions, positionName);
    if (supports.empty())
      continue;

    auto roundedTotalIt = roundedRiggingTotalByPosition.find(positionName);
    if (roundedTotalIt == roundedRiggingTotalByPosition.end())
      continue;
    const float roundedTotal = roundedTotalIt->second;
    if (roundedTotal <= 0.0f)
      continue;

    const bool areCollinear = AreSupportsCollinear(supports);
    const std::vector<float> *percentages =
        areCollinear ? GetLoadPercentagesForCount(supports.size()) : nullptr;

    if (percentages) {
      Point3 origin = ToPoint(*supports.front());
      Point3 direction = {1.0f, 0.0f, 0.0f};
      for (size_t i = 1; i < supports.size(); ++i) {
        Point3 candidate = Subtract(ToPoint(*supports[i]), origin);
        if (Norm(candidate) > kCollinearTolerance) {
          direction = candidate;
          break;
        }
      }

      std::sort(supports.begin(), supports.end(), [&](const Support *a, const Support *b) {
        const float aProj = Dot(Subtract(ToPoint(*a), origin), direction);
        const float bProj = Dot(Subtract(ToPoint(*b), origin), direction);
        return aProj < bProj;
      });

      for (size_t i = 0; i < supports.size(); ++i) {
        const float share = roundedTotal * ((*percentages)[i] / 100.0f);
        supports[i]->loadKg = RoundUpToNextFiveKg(share);
        supports[i]->loadSource = "Auto";
      }
      continue;
    }

    const float split = roundedTotal / static_cast<float>(supports.size());
    const float roundedSplit = RoundUpToNextFiveKg(split);
    for (Support *support : supports) {
      support->loadKg = roundedSplit;
      support->loadSource = "Auto";
    }
  }
}

} // namespace HoistWeightDistribution
