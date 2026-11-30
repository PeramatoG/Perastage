#pragma once

#include <wx/string.h>
#include <wx/window.h>

#include <map>
#include <set>
#include <vector>

struct HangPositionDialogResult {
  wxString selectedName;
  bool applySelectedPosition = true;
  std::map<wxString, wxString> renamedPositions;
  std::set<wxString> deletedPositions;
};

class MvrScene;

bool ShowHangPositionDialog(wxWindow *parent, const MvrScene &scene, const wxString &currentName,
                            HangPositionDialogResult *result);
void ApplySharedHangPositionChanges(
    const HangPositionDialogResult &result, bool updateFixtures,
    const std::vector<unsigned int> &fixtureRows, bool updateTrusses,
    const std::vector<unsigned int> &trussRows, bool updateSupports,
    const std::vector<unsigned int> &supportRows);
