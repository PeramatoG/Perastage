// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "tables/table_presentation_settings.h"

class IGuiPreferencesService;

namespace gui::scene_tables {

perastage::tables::PresentationSettings ReadTablePreferences(const IGuiPreferencesService &preferences);

// Merges deliberately changed tables into the latest user document.
bool StageTablePreferences(IGuiPreferencesService &preferences,
                           const perastage::tables::PresentationSettings &original,
                           const perastage::tables::PresentationSettings &draft);

bool CommitTablePreferences(IGuiPreferencesService &preferences,
                            const perastage::tables::PresentationSettings &original,
                            const perastage::tables::PresentationSettings &draft);

} // namespace gui::scene_tables
