#include "stock_run.h"
#include "trussdictionary.h"
#include "trussloader.h"
#include "uuidutils.h"
#include <algorithm>
#include <sstream>
#include <unordered_set>

namespace rigging {
// Counts in half-meter units. For fixed numbers of 3 m and 2 m pieces,
// replacing a 1 m piece by two halves can never improve the primary cost.
Run PlanRun(float lengthMm, StockSizes available) {
  Run run;
  if (!(lengthMm > 0 && lengthMm <= 1000000)) {
    run.diagnostic = "Truss span outside (0, 1000000] mm";
    if (std::isfinite(lengthMm) && lengthMm > 0)
      run.unfulfilledMm = lengthMm;
    return run;
  }
  int units = static_cast<int>(lengthMm / 500);
  constexpr std::array sizes{6, 4, 2, 1};
  const std::array enabled{available.threeMetres, available.twoMetres,
                           available.metre, available.halfMetre};
  std::tuple best{4001, 5, 0};
  std::array<int, 4> counts{};
  int center = 0;
  for (int c : {0, 1, 2, 4, 6}) {
    if (c > units || (units - c) % 2)
      continue;
    int half = (units - c) / 2;
    for (int a = half / 6; a >= 0; --a) {
      int rest = half - a * 6;
      for (int b = rest / 4; b >= 0; --b) {
        int tail = rest - b * 4;
        const int singles = available.metre ? tail / 2 : 0;
        std::array group{a, b, singles, tail - 2 * singles};
        int n = c != 0, distinct = 0, minimum = 7;
        for (size_t i = 0; i < 4; i++) {
          n += group[i] * 2;
          if (group[i] || sizes[i] == c) {
            if (!enabled[i]) {
              n = 4002;
              break;
            }
            ++distinct;
            minimum = sizes[i];
          }
        }
        auto cost = std::tuple{n, distinct, -minimum};
        if (cost < best) {
          best = cost;
          counts = group;
          center = c;
        }
      }
    }
  }
  if (std::get<0>(best) > 2000) {
    run.diagnostic = "No symmetric run with available stock";
    run.unfulfilledMm = lengthMm;
    return run;
  }
  auto append = [&](float mm, bool residual = false) {
    run.segments.push_back({run.spanMm, mm, residual});
    run.spanMm += mm;
  };
  for (int i = 0; i < 4; i++)
    for (int j = 0; j < counts[i]; j++)
      append(500.f * sizes[i]);
  if (center)
    append(500.f * center);
  for (int i = 3; i >= 0; i--)
    for (int j = 0; j < counts[i]; j++)
      append(500.f * sizes[i]);
  if (lengthMm > run.spanMm)
    append(lengthMm - run.spanMm, true);
  return run;
}

namespace {
// Removes supported finish adjectives as whole canonical tokens.
std::string SimplifyTrussFinishWords(const std::string &value) {
  const std::string normalized = TrussDictionary::NormalizeModelKey(value);
  if (normalized.empty())
    return normalized;

  static const std::unordered_set<std::string> kFinishWords = {
      "NEGRO", "NEGRA",  "NEGRAS",   "NEGROS",  "BLACK",
      "PLATA", "SILVER", "ALUMINIO", "ALUMINUM"};

  std::istringstream input(normalized);
  std::ostringstream output;
  std::string word;
  bool wroteWord = false;
  while (input >> word) {
    if (kFinishWords.find(word) != kFinishWords.end())
      continue;
    if (wroteWord)
      output << ' ';
    output << word;
    wroteWord = true;
  }
  return wroteWord ? output.str() : normalized;
}

// Builds prioritized canonical keys for Rider truss dictionary resolution.
std::vector<std::string>
BuildTrussDictionaryLookupKeys(const std::string &modelToken,
                               const std::string &trussName) {
  std::vector<std::string> keys;
  auto pushNormalized = [&](const std::string &key) {
    const std::string normalized = TrussDictionary::NormalizeModelKey(key);
    if (normalized.empty())
      return;
    if (std::find(keys.begin(), keys.end(), normalized) == keys.end())
      keys.push_back(normalized);
  };

  pushNormalized(modelToken);
  if (!modelToken.empty())
    pushNormalized("TRUSS " + modelToken);
  const std::string simplifiedModelToken = SimplifyTrussFinishWords(modelToken);
  if (!simplifiedModelToken.empty() &&
      simplifiedModelToken != TrussDictionary::NormalizeModelKey(modelToken)) {
    pushNormalized(simplifiedModelToken);
    pushNormalized("TRUSS " + simplifiedModelToken);
  }
  pushNormalized(trussName);
  const std::string simplifiedTrussName = SimplifyTrussFinishWords(trussName);
  if (simplifiedTrussName != TrussDictionary::NormalizeModelKey(trussName)) {
    pushNormalized(simplifiedTrussName);
    static const std::string kTrussPrefix = "TRUSS ";
    if (simplifiedTrussName.rfind(kTrussPrefix, 0) == 0)
      pushNormalized(simplifiedTrussName.substr(kTrussPrefix.size()));
    else
      pushNormalized(kTrussPrefix + simplifiedTrussName);
  }

  return keys;
}
} // namespace
StockResult Definitions::Prepare(const Segment &s, const Placement &start,
                                 const Lookup &lookup, MissingGeometry missing) {
  std::ostringstream label;
  label.imbue(std::locale::classic());
  label << "TRUSS ";
  if (!start.family.empty())
    label << start.family << " ";
  label << s.lengthMm / 1000 << "M";
  StockResult result;
  auto &t = result.instance;
  t.widthMm = start.widthMm;
  t.heightMm = start.heightMm;
  t.model = TrussDictionary::NormalizeModelKey(
      start.family.empty() ? label.str() : start.family);
  result.diagnostic =
      s.residual ? "Generic residual segment" : "Missing stock definition";
  if (!s.residual) {
    for (const auto &key :
         BuildTrussDictionaryLookupKeys(start.family, label.str())) {
      auto path = lookup(key);
      if (!path)
        continue;
      auto [it, inserted] = cache.try_emplace(*path);
      if (inserted) {
        Truss definition;
        if (LoadTrussDefinition(*path, definition))
          it->second = std::move(definition);
      }
      if (!it->second) {
        result.diagnostic = "Stock geometry unavailable";
        continue;
      }
      const auto &definition = *it->second;
      if (!(std::abs(definition.lengthMm - s.lengthMm) <= 0.01f)) {
        result.diagnostic = "Stock length mismatch";
        continue;
      }
      if (definition.symbolFile.empty() && missing == MissingGeometry::Generic) {
        result.diagnostic = "Stock geometry unavailable";
        continue;
      }
      t = definition;
      if (t.modelFile.empty())
        t.modelFile = *path;
      if (t.widthMm <= 0)
        t.widthMm = start.widthMm;
      if (t.heightMm <= 0)
        t.heightMm = start.heightMm;
      // Rider retains the dictionary archive even when drawing a dummy box.
      if (t.symbolFile.empty()) {
        result.diagnostic = "Stock geometry unavailable";
        continue;
      }
      result.resolved = true;
      result.diagnostic.clear();
      break;
    }
  }
  t.uuid = GenerateUuid();
  t.name = label.str();
  t.layer = start.layer;
  t.positionName = start.position;
  t.lengthMm = s.lengthMm;
  t.transform = start.pose;
  for (int i = 0; i < 3; i++)
    t.transform.o[i] += s.offsetMm * t.transform.u[i];
  return result;
}
} // namespace rigging
