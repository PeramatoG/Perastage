// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include <wx/panel.h>
#include <wx/dataview.h>

#include "stable_dataview_identity_index.h"
#include "tables/table_schema.h"

class IGuiConfigServices;

namespace gui {
class SceneEntityTable final : public wxPanel {
public:
  SceneEntityTable(wxWindow &parent, IGuiConfigServices &services, perastage::tables::Id id);
  ~SceneEntityTable() override;
  bool IsActivePage() const;
  perastage::tables::Id TableId() const { return id_; }

private:
  void QueueRefresh(bool rebuild);
  void Reload();
  void SyncSelection();
  void SelectFromTable();
  void Inspect();
  void SelectLinkedFixtures();
  void DeleteSelection();
  std::vector<std::string> Selected(bool modeledOnly) const;

  IGuiConfigServices &services_;
  perastage::tables::Id id_;
  wxDataViewListCtrl *table_;
  StableDataViewIdentityIndex identities_;
  std::size_t subscription_;
  bool refreshPending_ = false, reloadPending_ = false;
};
} // namespace gui
