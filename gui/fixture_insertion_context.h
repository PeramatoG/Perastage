// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <functional>
#include <wx/gdicmn.h>
#include <wx/weakref.h>

class wxWindow;

enum class FixtureInsertionResult { Rejected, Inserted, PlacementStarted };

struct FixtureInsertionContext {
  wxWeakRef<wxWindow> viewport;
  wxPoint dropPosition;
  std::function<void()> placementEnded;
};
