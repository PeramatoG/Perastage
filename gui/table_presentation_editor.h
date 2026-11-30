// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "tables/table_presentation_settings.h"
#include <wx/panel.h>

class IGuiPreferencesService;
class wxButton;
class wxCheckListBox;
class wxChoice;
class wxListBox;
class wxSearchCtrl;
class wxSpinCtrl;
class wxStaticText;

namespace gui::scene_tables {

enum class EditorAction { Configure, SaveAs, Manage };

struct PresetChoice {
  std::string id;
  wxString label;
};
std::vector<PresetChoice> PresetChoices(const perastage::tables::Schema &schema,
                                       const perastage::tables::TablePresentation &table);

class TablePresentationEditor : public wxPanel {
public:
  explicit TablePresentationEditor(wxWindow *parent, bool chooseTable = true);
  void Load(const IGuiPreferencesService &preferences,
            std::optional<perastage::tables::Id> table = {});
  bool Stage(IGuiPreferencesService &preferences) const;
  bool Save(IGuiPreferencesService &preferences) const;
  void UseCurrentWidths(perastage::tables::ColumnLayout columns);
  bool NamePreset(bool duplicate = false, bool rename = false);

private:
  const perastage::tables::Schema &Schema() const;
  perastage::tables::TablePresentation &Current();
  void RefreshControls(std::string_view selected = {});
  void RefreshPresetChoice();
  void RefreshPreview();
  void RefreshSelectedColumn();
  void RefreshActions();
  void SetStatus(const wxString &message);
  void ToggleColumn(int row);
  void MoveColumn(int direction);
  void SetWidth(std::optional<int> value);
  void ChangePreset(int row);
  void DeletePreset();
  void UpdatePreset();
  void ResetPreset();
  std::string SelectedColumn() const;

  const IGuiPreferencesService *preferences = nullptr;
  perastage::tables::PresentationSettings original;
  perastage::tables::PresentationSettings draft;
  std::vector<std::string> displayedColumns;
  std::vector<PresetChoice> presets;
  std::size_t tableIndex = 0;
  bool filling = false;
  wxChoice *tableChoice = nullptr;
  wxChoice *presetChoice = nullptr;
  wxSearchCtrl *search = nullptr;
  wxCheckListBox *columns = nullptr;
  wxListBox *preview = nullptr;
  wxSpinCtrl *width = nullptr;
  wxButton *resetWidth = nullptr;
  wxButton *up = nullptr;
  wxButton *down = nullptr;
  wxButton *saveAs = nullptr;
  wxButton *duplicateButton = nullptr;
  wxButton *renameButton = nullptr;
  wxButton *update = nullptr;
  wxButton *remove = nullptr;
  wxButton *reset = nullptr;
  wxStaticText *status = nullptr;
};

bool ShowTablePresentationEditor(wxWindow *parent, IGuiPreferencesService &preferences,
                                 perastage::tables::Id table, EditorAction action,
                                 perastage::tables::ColumnLayout nativeWidths = {});

} // namespace gui::scene_tables
