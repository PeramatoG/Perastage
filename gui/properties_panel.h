// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "units/geometry_display.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>
#include <wx/colour.h>
#include <wx/scrolwin.h>

class wxStaticText;
class wxGridSizer;
class wxSpinButton;

namespace gui::properties {
struct Choice {
  std::vector<wxString> options;
  int selected;
  bool operator==(const Choice &) const = default;
};
struct ReferenceOption {
  wxString label;
  std::optional<std::string> id;
  bool operator==(const ReferenceOption &) const = default;
};
struct ReferenceChoice {
  std::vector<ReferenceOption> options;
  std::optional<std::string> selected;
  wxString placeholder;
  bool operator==(const ReferenceChoice &) const = default;
};
struct ReferenceSelection {
  std::string id;
  bool operator==(const ReferenceSelection &) const = default;
};
struct Font {
  std::string reference;
  bool bold, italic;
  bool operator==(const Font &) const = default;
};
struct Action {
  std::string icon;
  bool operator==(const Action &) const = default;
};
struct NumberStep {
  int direction;
  bool operator==(const NumberStep &) const = default;
};
struct NumberFormat {
  int decimals = 3;
  int characters = 9;
  double increment = 1;
  double minimum = -1e9;
  double maximum = 1e9;
  std::optional<Units::DistanceUnitSystem> geometryUnits;
  double Presented(double value) const {
    return geometryUnits ? Units::GeometryDisplay(value, *geometryUnits) : value;
  }
  bool operator==(const NumberFormat &) const = default;
};
using Value = std::variant<wxString, double, bool, Choice, wxColour, Font, Action, std::int64_t, ReferenceChoice, ReferenceSelection, NumberStep>;
struct Row {
  int id;
  wxString label;
  Value value;
  bool editable = false;
  bool multiline = false;
  NumberFormat number;
  std::string key;
  wxString hint;
  wxString reason;
  wxString compactGroup;
  wxString compactLabel;
  bool stepper = true;
  std::optional<wxColour> swatch;
  bool operator==(const Row &) const = default;
};
struct Section {
  wxString label;
  std::vector<Row> rows;
  std::string key;
  bool collapsed = false;
  bool operator==(const Section &) const = default;
};
struct Sheet {
  std::size_t generation = 0;
  wxString title;
  std::vector<Section> sections;
  wxString summary;
  bool startAtTopOnSelection = false;
  bool operator==(const Sheet &) const = default;
};

class Panel final : public wxScrolledWindow {
public:
  using Read = std::function<Sheet()>;
  using Commit = std::function<bool(int, const Value &)>;
  using ToggleSection = std::function<void(const std::string &, bool)>;
  Panel(wxWindow *parent, Read read, Commit commit, ToggleSection toggleSection = {});
  void RequestRefresh();

private:
  void Rebuild();
  void ResizeCompactRows();
  bool UpdateKeyedRows(const Sheet &next);
  void AddRow(wxSizer &section, const Row &row, wxSizer *actions = nullptr);
  void AddKeyedRow(wxWindow &parent, wxSizer &section, const Row &row);
  void Submit(int id, const Value &value);

  Read read_;
  Commit commit_;
  ToggleSection toggleSection_;
  wxStaticText *title_ = nullptr;
  wxStaticText *summary_ = nullptr;
  struct KeyedControl {
    std::string key;
    wxWindow *value;
    wxSpinButton *stepper = nullptr;
    wxWindow *swatch = nullptr;
  };
  std::vector<KeyedControl> keyedControls_;
  std::vector<wxGridSizer *> compactRows_;
  std::size_t bodyRevision_ = 0;
  Sheet sheet_;
  wxPanel *body_ = nullptr;
  wxStaticText *status_ = nullptr;
  bool pending_ = false;
  bool sizePending_ = false;
  bool rejected_ = false;
  bool committing_ = false;
};
} // namespace gui::properties
