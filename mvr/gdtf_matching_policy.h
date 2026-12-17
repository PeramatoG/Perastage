#pragma once
#include <array>
#include <string>

namespace mvr::gdtf_catalog_matcher {
enum class RevisionPriority { Latest, ManufacturerFirst, ManufacturerOnly, Rating };
enum class Acceptance { Strict, Balanced, Extended };
enum class Review { Automatic, Uncertain, Always };
enum class Detail { Compact, Standard, Detailed };

struct MatchingPolicy {
  RevisionPriority priority = RevisionPriority::Latest;
  Acceptance acceptance = Acceptance::Balanced;
  Review review = Review::Uncertain;
  Detail detail = Detail::Standard;
  bool remember = true;
  bool infer = true;
  bool refresh = false;
  bool preselect = true;
  bool operator==(const MatchingPolicy &) const = default;
};

inline constexpr std::array keys{"gdtf_match_revision", "gdtf_match_acceptance",
                                 "gdtf_match_review", "gdtf_match_detail",
                                 "gdtf_match_remember", "gdtf_match_infer", "gdtf_match_refresh",
                                 "gdtf_match_preselect"};

template <class Preferences>
MatchingPolicy ReadPolicy(const Preferences &cfg) {
  auto value = [&](int index, int limit, int fallback) {
    const auto text = cfg.GetValue(keys[index]).value_or("");
    return text.size() == 1 && text[0] >= '0' && text[0] <= '0' + limit
        ? text[0] - '0' : fallback;
  };
  return {static_cast<RevisionPriority>(value(0, 3, 0)),
          static_cast<Acceptance>(value(1, 2, 1)),
          static_cast<Review>(value(2, 2, 1)),
          static_cast<Detail>(value(3, 2, 1)), value(4, 1, 1) != 0,
          value(5, 1, 1) != 0, value(6, 1, 0) != 0, value(7, 1, 1) != 0};
}
} // namespace mvr::gdtf_catalog_matcher
