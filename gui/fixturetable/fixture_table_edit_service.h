#pragma once

#include "organization/position_identity.h"
#include "properties/scene_property_edits.h"

#include "mvrscene.h"
#include "tables/model_columns.h"
#include "scene_object_identity.h"
#include "units/units.h"
#include <span>
#include <string>
#include <unordered_set>
#include <vector>
#include <wx/dataview.h>

class wxDataViewListCtrl;

namespace FixtureTableEditService {

class ISceneAdapter {
public:
  virtual ~ISceneAdapter() = default;
  virtual void PushUndoState(const std::string &description) = 0;
  virtual MvrScene &GetScene() = 0;
  virtual perastage::query::PropertyEditAccess GetPropertyEditAccess() const = 0;
  virtual Units::DistanceUnitSystem GetDistanceUnitSystem() const = 0;
  virtual Units::WeightUnitSystem GetWeightUnitSystem() const = 0;
};

std::vector<int> BuildOrderedRows(const std::vector<int> &selectedRows,
                                  const std::vector<int> &selectionOrder);

void PropagateTypeValues(wxDataViewListCtrl *table,
                         const wxDataViewItemArray &selections, int col);

void UpdateSceneData(ISceneAdapter &adapter, wxDataViewListCtrl *table,
                     const std::vector<std::string> &rowUuids,
                     const std::vector<wxString> &gdtfPaths,
                     const std::unordered_set<std::string> *manualCategoryUuids = nullptr,
                     perastage::organization::PositionKeys *changedWeightPositions = nullptr,
                     bool logChanges = true);

void UpdatePatchForRows(ISceneAdapter &adapter, wxDataViewListCtrl *table,
                        const std::vector<std::string> &rowUuids,
                        bool logChanges = true);

void UpdateAppearanceForRows(ISceneAdapter &adapter, wxDataViewListCtrl *table,
                             const std::vector<std::string> &rowUuids,
                             bool logChanges = true);

void UpdateCategoryForRows(
    ISceneAdapter &adapter, wxDataViewListCtrl *table,
    const std::vector<std::string> &rowUuids,
    const std::unordered_set<std::string> *manualCategoryUuids = nullptr,
    bool logChanges = true);

void UpdateCategoryForRows(
    ISceneAdapter &adapter, wxDataViewListCtrl *table,
    const std::vector<std::string> &rowUuids,
    const std::vector<unsigned int> &targetRows,
    const std::unordered_set<std::string> *manualCategoryUuids = nullptr,
    bool logChanges = true);

void UpdateFullRowData(ISceneAdapter &adapter, wxDataViewListCtrl *table,
                       const std::vector<std::string> &rowUuids,
                       const std::vector<wxString> &gdtfPaths,
                       const std::unordered_set<std::string> *manualCategoryUuids = nullptr,
                       perastage::organization::PositionKeys *changedWeightPositions = nullptr,
                       bool logChanges = true, int editedColumn = -1);

void ApplyTextChanges(ISceneAdapter &adapter, wxDataViewListCtrl *table,
                      const std::vector<std::string> &rowUuids,
                      const std::vector<int> &selectedRows,
                      FixtureTableColumns::Column field, bool logChanges = true);

void LogUpdatedFixtures(
    const MvrScene &scene,
    std::span<const perastage::scene_identity::ObjectReference> affected);

} // namespace FixtureTableEditService
