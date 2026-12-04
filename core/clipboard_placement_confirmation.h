#pragma once

#include <functional>
#include <string>

namespace scene_clipboard {

using CommitPlacement = std::function<std::string(const std::string &, const std::function<void()> &)>;

// The commit captures history before finalizing Magnet and creating the next clone.
inline std::string ConfirmSinglePlacement(
    const std::string &uuid, const std::function<void()> &finalizePlacement,
    const CommitPlacement &commit) {
  return commit ? commit(uuid, finalizePlacement) : std::string{};
}

} // namespace scene_clipboard
