/* This file is part of Perastage. */
#pragma once
#include "fixture.h"
#include <charconv>
#include <string_view>
namespace fixture_identity {
inline bool ParseInteger(const std::string &text, int &value) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return false;
  auto input = std::string_view(text).substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
  if (input.front() == '+') {
    input.remove_prefix(1);
    if (!input.empty() && input.front() == '-') return false;
  }
  if (input.empty()) return false;
  int parsed = 0;
  const auto result = std::from_chars(input.data(), input.data() + input.size(), parsed);
  if (result.ec != std::errc{} || result.ptr != input.data() + input.size()) return false;
  value = parsed;
  return true;
}
struct Values { std::string text; int numeric = 0; };
inline Values Resolve(const Fixture &fixture) {
  if (fixture.identifierSource) {
    const int original = fixture.identifierSource->selectionIdAtImport;
    if (fixture.fixtureId != original) {
      // Only renumber a matching label. Clearing selection must also remove
      // any positive fallback that would silently reassign it on reload.
      int label = 0;
      const bool linked = fixture.fixtureIdText.find_first_not_of(" \t\r\n") == std::string::npos ||
          (ParseInteger(fixture.fixtureIdText, label) &&
           (label == original || label == 0 || (label > 0 && !fixture.fixtureId)));
      return {linked ? std::to_string(fixture.fixtureId) : fixture.fixtureIdText, fixture.fixtureId};
    }
    return {fixture.fixtureIdText, fixture.fixtureIdNumeric};
  }
  const int numeric = fixture.fixtureId != 0 ? fixture.fixtureId : fixture.fixtureIdNumeric;
  const bool aliasEdited = fixture.fixtureId != 0 && fixture.fixtureId != fixture.fixtureIdNumeric;
  const auto text = aliasEdited ? std::to_string(numeric) : fixture.fixtureIdText;
  return {text.empty() && numeric != 0 ? std::to_string(numeric) : text, numeric};
}
} // namespace fixture_identity
