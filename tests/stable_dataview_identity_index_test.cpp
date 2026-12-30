#include "stable_dataview_identity_index.h"
#include "visual_selection.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <iostream>
#include <numeric>
#include <string_view>
#include <string>
#include <vector>

namespace {
void CheckIdentityWorkload(unsigned count, bool report) {
  gui::StableDataViewIdentityIndex index;
  std::vector<std::string> uuids;
  std::vector<std::string> requested;
  for (unsigned row = 0; row < count; ++row) {
    uuids.push_back("fixture-" + std::to_string(row));
    assert(index.Add(row + 1, uuids.back()));
    index.SetModelRow(row + 1, row);
  }

  constexpr unsigned samples = 1000;
  for (unsigned i = 0; i < samples; ++i)
    requested.push_back(uuids[(i * 73u + 97u) % count]);

  using Clock = std::chrono::steady_clock;
  unsigned linearComparisons = 0;
  std::vector<unsigned> expected;
  auto start = Clock::now();
  for (const auto &uuid : requested) {
    const auto it = std::find_if(uuids.begin(), uuids.end(), [&](const auto &candidate) {
      ++linearComparisons;
      return candidate == uuid;
    });
    assert(it != uuids.end());
    expected.push_back(static_cast<unsigned>(it - uuids.begin()));
  }
  const auto linearElapsed = Clock::now() - start;

  start = Clock::now();
  for (unsigned i = 0; i < samples; ++i)
    assert(index.ModelRowForUuid(requested[i]) == expected[i]);
  const auto lookupElapsed = Clock::now() - start;

  start = Clock::now();
  const auto selected = index.PruneExistingUuids(requested);
  const auto selectionElapsed = Clock::now() - start;
  assert(selected.size() == std::min(samples, count));
  assert(std::equal(selected.begin(), selected.end(), requested.begin()));

  const auto generation = index.Generation();
  start = Clock::now();
  for (unsigned i = 0; i < samples; ++i) {
    const auto key = index.KeyForUuid(requested[i]);
    assert(key);
    index.SetMetadata(*key, {"resource.glb", {}});
  }
  const auto updateElapsed = Clock::now() - start;
  assert(index.Generation() == generation);
  assert(index.MetadataForKey(expected.back() + 1)->modelPath == "resource.glb");
  assert(linearComparisons > samples);

  if (report) {
    const auto microseconds = [](auto elapsed) {
      return std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();
    };
    std::cout << count << ' ' << linearComparisons << ' '
              << microseconds(linearElapsed) << ' ' << microseconds(lookupElapsed)
              << ' ' << microseconds(selectionElapsed) << ' '
              << microseconds(updateElapsed) << '\n';
  }
}
} // namespace

int main(int argc, char **argv) {
  using Ids = std::vector<std::string>;
  const Ids keys{"a", "hidden", "z", "q", "f"};
  const int numbers[]{50, 25, 30, 10, 70};
  auto range = [&](bool ascending, int start, int end, Ids previous = {}) {
    return gui::VisualSelection({2, 4, 3, 0}, start, end,
        [&](unsigned a, unsigned b) {
          return ascending ? numbers[a] < numbers[b] : numbers[a] > numbers[b];
        }, [&](unsigned row) { return keys[row]; }, previous);
  };
  assert(range(true, 3, 4) == Ids({"q", "z", "a", "f"}));
  assert(range(false, 4, 3) == Ids({"f", "a", "z", "q"}));
  assert(range(true, 4, 3) == Ids({"f", "a", "z", "q"}));
  assert(range(false, 3, 4, {"a", "f"}) == Ids({"a", "f", "q", "z"}));
  gui::StableDataViewIdentityIndex index;
  assert(index.Add(10, "truss-a", {"/show/a/model.glb", "/show/a/symbol.glb"}));
  assert(index.Add(20, "truss-b", {"/show/b/model.glb", "/show/b/symbol.glb"}));

  assert(index.UuidForKey(10) == "truss-a");
  assert(index.KeyForUuid("truss-b").value() == 20);

  const auto *metadata = index.MetadataForKey(10);
  assert(metadata != nullptr);
  assert(metadata->modelPath == "/show/a/model.glb");

  const std::vector<std::uintptr_t> sortedKeys{20, 10};
  const std::vector<std::string> sortedUuids = index.UuidsForKeys(sortedKeys);
  assert((sortedUuids == std::vector<std::string>{"truss-b", "truss-a"}));

  const std::vector<std::string> pruned =
      index.PruneExistingUuids({"missing", "truss-a", "truss-a", "truss-b"});
  assert((pruned == std::vector<std::string>{"truss-a", "truss-b"}));

  assert(!index.Add(30, "truss-a"));
  assert(index.HasDuplicateUuid());
  assert(index.UuidForKey(30).empty());
  const auto beforeDuplicate = index.Generation();
  assert(!index.Add(10, "truss-b"));
  assert(index.UuidForKey(10) == "truss-a");
  assert(index.MetadataForKey(10)->modelPath == "/show/a/model.glb");
  assert(index.Generation() == beforeDuplicate);
  index.SetModelRow(10, 0);
  index.SetModelRow(20, 1);
  assert(index.ModelRowForUuid("truss-b") == 1);
  index.ClearModelRows();
  assert(!index.ModelRowForUuid("truss-b"));
  index.SetModelRow(20, 0);
  assert(index.ModelRowForUuid("truss-b") == 0);

  index.RemoveKey(10);
  assert(!index.KeyForUuid("truss-a").has_value());
  assert(index.MetadataForKey(10) == nullptr);

  index.Clear();
  assert(index.UuidForKey(20).empty());
  assert(!index.HasDuplicateUuid());
  const bool report = argc > 1 && std::string_view(argv[1]) == "--benchmark";
  if (report)
    std::cout << "rows comparisons linear_us indexed_us selection_us update_us\n";
  for (const unsigned count : {100u, 1000u, 10000u})
    CheckIdentityWorkload(count, report);
  return 0;
}
