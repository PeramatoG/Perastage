// This file is part of Perastage. License: GPL-3.0-or-later.
#include "table_presentation_preferences.h"

#include "guiconfigservices.h"

namespace gui::scene_tables {
using namespace perastage::tables;

PresentationSettings ReadTablePreferences(const IGuiPreferencesService &preferences) {
  return ReadPresentationSettings(preferences.GetValue(kPresentationPreferenceKey).value_or(""));
}

bool StageTablePreferences(IGuiPreferencesService &preferences,
                           const PresentationSettings &original,
                           const PresentationSettings &draft) {
  auto current = ReadTablePreferences(preferences);
  bool changed = false;
  for (const auto &schema : Registry()) {
    const auto *key = schema.key;
    const auto edited = draft.tables.find(key);
    if (edited == draft.tables.end())
      continue;
    const auto before = original.tables.find(key);
    const auto defaults = TablePresentation{std::string(kDefaultPreset), NormalizeLayout(schema, {}), {}};
    const auto &baseline = before == original.tables.end() ? defaults : before->second;
    if (edited->second == baseline)
      continue;
    auto &live = current.For(schema);
    if (current.readOnly || (live != baseline && live != edited->second))
      return false;
    live = edited->second;
    changed = true;
  }
  if (!changed)
    return true;
  const auto value = WritePresentationSettings(current);
  if (!value)
    return false;
  preferences.SetValue(kPresentationPreferenceKey, *value);
  return true;
}

bool CommitTablePreferences(IGuiPreferencesService &preferences,
                            const PresentationSettings &original,
                            const PresentationSettings &draft) {
  const auto before = preferences.GetValue(kPresentationPreferenceKey);
  if (!StageTablePreferences(preferences, original, draft))
    return false;
  if (preferences.GetValue(kPresentationPreferenceKey) == before || preferences.SaveUserConfig())
    return true;
  if (before)
    preferences.SetValue(kPresentationPreferenceKey, *before);
  else
    preferences.RemoveKey(kPresentationPreferenceKey);
  return false;
}
} // namespace gui::scene_tables
