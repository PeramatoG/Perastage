#include "clipboard_placement_confirmation.h"

#include <cassert>
#include <vector>

// Records the authored state before Magnet can modify an existing group.
int main() {
  std::vector<std::string> events;
  const std::string next = scene_clipboard::ConfirmSinglePlacement(
      "current", [&]() { events.push_back("magnet"); },
      [&](const std::string &uuid, const std::function<void()> &finalize) {
        events.push_back("undo");
        finalize();
        events.push_back("confirm:" + uuid);
        return std::string("next");
      });
  assert(next == "next");
  assert((events == std::vector<std::string>{"undo", "magnet", "confirm:current"}));

  events.clear();
  const std::function<void()> canceledFinalize;
  assert(!canceledFinalize);
  assert(events.empty());
  return 0;
}
