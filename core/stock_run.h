#pragma once
#include "truss.h"
#include <functional>
#include <unordered_map>
#include <vector>

namespace rigging {
struct Segment {
  float offsetMm, lengthMm;
  bool residual;
};
struct Run {
  std::vector<Segment> segments;
  float spanMm = 0, unfulfilledMm = 0;
  std::string diagnostic;
};
struct StockSizes {
  bool threeMetres = true, twoMetres = true, metre = true, halfMetre = true;
};
Run PlanRun(float lengthMm, StockSizes available = {});
struct Placement {
  Matrix pose;
  std::string layer, position, family;
  float widthMm, heightMm;
};
struct StockResult {
  Truss instance;
  bool resolved = false;
  std::string diagnostic;
};
using Lookup = std::function<std::optional<std::string>(const std::string &)>;
enum class MissingGeometry { Generic, PreserveDictionaryBinding };
class Definitions {
  std::unordered_map<std::string, std::optional<Truss>> cache;

public:
  void RegisterLoaded(const Truss &stock) { cache[stock.modelFile] = stock; }
  StockResult Prepare(const Segment &segment, const Placement &start,
                      const Lookup &lookup,
                      MissingGeometry missing = MissingGeometry::Generic);
};
} // namespace rigging
