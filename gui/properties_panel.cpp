// This file is part of Perastage. License: GPL-3.0-or-later.
#include "properties_panel.h"
#include "document_font_choice.h"
#include "outline_icon.h"

#include <algorithm>
#include <cmath>
#include <wx/button.h>
#include <wx/bmpbuttn.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/collpane.h>
#include <wx/clrpicker.h>
#include <wx/intl.h>
#include <wx/numformatter.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/spinbutt.h>
#include <wx/stattext.h>
#include <wx/statbox.h>
#include <wx/textctrl.h>
#include <wx/wrapsizer.h>
#include <wx/wupdlock.h>
#include <wx/scopeguard.h>

namespace gui::properties {
namespace {
wxString FormatNumber(double value, const NumberFormat &format) {
  return wxNumberFormatter::ToString(format.Presented(value), format.decimals, wxNumberFormatter::Style_None);
}

wxString KeyedText(const Row &row) {
  if (const auto *number = std::get_if<double>(&row.value)) return FormatNumber(*number, row.number);
  if (const auto *integer = std::get_if<std::int64_t>(&row.value)) return wxString::FromUTF8(std::to_string(*integer));
  if (const auto *text = std::get_if<wxString>(&row.value)) return *text;
  return row.hint;
}

bool HasChoicePlaceholder(const ReferenceChoice &choice) {
  return !choice.selected || std::ranges::none_of(choice.options, [&](const auto &option) {
    return option.id == choice.selected;
  });
}

void SetKeyedControl(wxWindow &control, const Row &row, wxSpinButton *stepper = nullptr, wxWindow *swatch = nullptr) {
  if (const auto *references = std::get_if<ReferenceChoice>(&row.value)) {
    auto &choice = static_cast<wxChoice &>(control);
    choice.Clear();
    if (HasChoicePlaceholder(*references)) choice.Append(references->placeholder);
    int selected = 0;
    for (const auto &option : references->options) {
      const auto index = choice.Append(option.label);
      if (references->selected && option.id == references->selected) selected = index;
    }
    choice.SetSelection(selected);
    choice.Enable(row.editable);
  } else if (const auto *color = std::get_if<wxColour>(&row.value)) {
    static_cast<wxColourPickerCtrl &>(control).SetColour(*color);
  } else {
    auto &input = static_cast<wxTextCtrl &>(control);
    input.ChangeValue(KeyedText(row));
    input.SetHint(row.hint);
    input.SetEditable(row.editable);
    const auto window = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
    auto background = wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE);
    if (background == window) {
      const auto ink = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
      background = wxColour((7 * window.Red() + ink.Red()) / 8,
                            (7 * window.Green() + ink.Green()) / 8,
                            (7 * window.Blue() + ink.Blue()) / 8);
    }
    input.SetBackgroundColour(row.editable ? wxNullColour : background);
    input.Refresh();
  }
  if (swatch && row.swatch) {
    swatch->SetBackgroundColour(*row.swatch);
    swatch->SetToolTip(KeyedText(row));
    swatch->Refresh();
  }
  if (stepper) {
    stepper->Enable(row.editable);
    stepper->SetToolTip(row.label + "\n" + row.reason);
    const auto value = KeyedText(row);
    control.SetToolTip(row.label + "\n" + (value.empty() ? row.hint : value) + "\n" + row.reason);
  } else {
    control.SetToolTip(row.reason);
  }
}

void AddNumber(wxWindow *parent, wxSizer &line, const Row &row, double value,
               const std::function<void(const Value &)> &submit) {
  const auto format = row.number;
  const auto initial = FormatNumber(value, format);
  auto *input = new wxTextCtrl(parent, wxID_ANY, initial, wxDefaultPosition,
      wxDefaultSize, row.editable ? wxTE_PROCESS_ENTER : wxTE_READONLY);
  input->SetName(row.label);
  const auto width = input->GetTextExtent(wxString('0', format.characters)).x +
                     input->FromDIP(14);
  const auto height = input->GetBestSize().y;
  input->SetMinSize(wxSize(width, height));
  line.Add(input, 0, wxALIGN_CENTER_VERTICAL);
  if (!row.editable) return;

  input->SetToolTip(_("Press Enter to apply or Esc to cancel."));
  double displayed = value;
  wxNumberFormatter::FromString(initial, &displayed);
  const auto apply = [input, initial, displayed, submit] {
    const auto text = input->GetValue();
    if (text == initial) return;
    double number;
    if (!wxNumberFormatter::FromString(text, &number) || !std::isfinite(number)) {
      submit(text);
    } else if (number == displayed) {
      input->ChangeValue(initial);
    } else {
      submit(number);
    }
  };
  const auto step = [input, initial, value, format, apply, submit](int direction) {
    const auto text = input->GetValue();
    double number = value;
    if (text != initial &&
        (!wxNumberFormatter::FromString(text, &number) || !std::isfinite(number))) {
      apply();
      return;
    }
    const auto next = std::clamp(number + direction * format.increment,
                                 format.minimum, format.maximum);
    if (next != number) {
      input->ChangeValue(FormatNumber(next, format));
      submit(next);
    }
  };
  input->Bind(wxEVT_TEXT_ENTER, [apply](wxCommandEvent &) { apply(); });
  input->Bind(wxEVT_CHAR_HOOK, [input, initial, step](wxKeyEvent &event) {
    switch (event.GetKeyCode()) {
    case WXK_ESCAPE: input->ChangeValue(initial); break;
    case WXK_UP: step(1); break;
    case WXK_DOWN: step(-1); break;
    default: event.Skip(); break;
    }
  });

  auto *arrows = new wxSpinButton(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                  wxSP_VERTICAL | wxSP_ARROW_KEYS);
  arrows->SetName(row.label);
  arrows->SetRange(-1, 1);
  arrows->SetValue(0);
#ifdef __WXGTK__
  // GTK draws the two arrow targets side by side.
  arrows->SetMinSize(wxSize(parent->FromDIP(48), height));
#else
  arrows->SetMinSize(wxSize(arrows->GetBestSize().x, height));
#endif
  const auto spin = [step](int direction, wxSpinEvent &event) {
    event.Veto();
    step(direction);
  };
  arrows->Bind(wxEVT_SPIN_UP, [spin](wxSpinEvent &event) { spin(1, event); });
  arrows->Bind(wxEVT_SPIN_DOWN, [spin](wxSpinEvent &event) { spin(-1, event); });
  line.Add(arrows, 0, wxALIGN_CENTER_VERTICAL);
}
} // namespace

Panel::Panel(wxWindow *parent, Read read, Commit commit, ToggleSection toggleSection)
    : wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                       wxVSCROLL | wxTAB_TRAVERSAL),
      read_(std::move(read)), commit_(std::move(commit)), toggleSection_(std::move(toggleSection)) {
  SetScrollRate(0, FromDIP(12));
  auto *outer = new wxBoxSizer(wxVERTICAL);
  status_ = new wxStaticText(this, wxID_ANY, wxEmptyString);
  outer->Add(status_, 0, wxEXPAND | wxALL, FromDIP(8));
  status_->Hide();
  SetSizer(outer);
  if (toggleSection_) {
    Bind(wxEVT_SIZE, [this](wxSizeEvent &event) {
      event.Skip();
      if (sizePending_ || compactRows_.empty()) return;
      sizePending_ = true;
      CallAfter([this] {
        sizePending_ = false;
        ResizeCompactRows();
      });
    });
  }
}

void Panel::RequestRefresh() {
  if (pending_ || committing_) return;
  pending_ = true;
  CallAfter([this] {
    pending_ = false;
    if (!committing_) Rebuild();
  });
}

void Panel::Rebuild() {
  const auto next = read_();
  if (body_ && next == sheet_ && !rejected_) {
    if (status_->IsShown()) {
      status_->Hide();
      Layout();
      FitInside();
    }
    return;
  }
  if (!rejected_ && UpdateKeyedRows(next)) return;
  int scrollX = 0, scrollY = 0;
  wxString focusedName;
  const bool resetView = next.startAtTopOnSelection && sheet_.generation != next.generation;
  if (body_ && !resetView && (sheet_.title == next.title || toggleSection_)) {
    GetViewStart(&scrollX, &scrollY);
    if (auto *focused = wxWindow::FindFocus(); focused && body_->IsDescendant(focused))
      focusedName = focused->GetName();
  }
  wxWindowUpdateLocker lock(this);
  ++bodyRevision_;
  sheet_ = next;
  keyedControls_.clear();
  compactRows_.clear();
  if (body_) {
    GetSizer()->Detach(body_);
    body_->Destroy();
  }
  body_ = new wxPanel(this);
  if (toggleSection_) body_->SetMinSize(wxSize(FromDIP(100), -1));
  auto *content = new wxBoxSizer(wxVERTICAL);
  title_ = new wxStaticText(body_, wxID_ANY, sheet_.title,
                                wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
  title_->SetFont(title_->GetFont().Bold());
  content->Add(title_, 0, wxEXPAND | wxALL, FromDIP(8));
  summary_ = new wxStaticText(body_, wxID_ANY, sheet_.summary, wxDefaultPosition,
                              wxDefaultSize, wxST_ELLIPSIZE_END);
  summary_->SetToolTip(sheet_.summary);
  content->Add(summary_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(8));
  summary_->Show(!sheet_.summary.empty());
  for (const auto &section : sheet_.sections) {
    wxCollapsiblePane *collapse = nullptr;
    if (toggleSection_ && !section.key.empty()) {
      collapse = new wxCollapsiblePane(body_, wxID_ANY, section.label,
          wxDefaultPosition, wxDefaultSize, wxCP_NO_TLW_RESIZE);
      collapse->Collapse(section.collapsed);
      collapse->SetMinSize(wxSize(FromDIP(100), -1));
    }
    auto *box = new wxStaticBoxSizer(wxVERTICAL, collapse ? collapse->GetPane() : body_,
                                     collapse ? wxString{} : section.label);
    wxWrapSizer *actions = nullptr;
    wxGridSizer *compact = nullptr;
    wxString compactGroup;
    for (const auto &row : section.rows) {
      if (!row.compactGroup.empty()) {
        if (!compact || compactGroup != row.compactGroup) {
          compactGroup = row.compactGroup;
          auto *parent = box->GetStaticBox();
          box->Add(new wxStaticText(parent, wxID_ANY, compactGroup), 0,
                   wxLEFT | wxRIGHT, FromDIP(6));
          compact = new wxGridSizer(3, FromDIP(4), FromDIP(4));
          compactRows_.push_back(compact);
          box->Add(compact, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(6));
        }
        auto *cell = new wxPanel(box->GetStaticBox());
        auto *fields = new wxBoxSizer(wxVERTICAL);
        AddKeyedRow(*cell, *fields, row);
        cell->SetSizer(fields);
        compact->Add(cell, 0, wxEXPAND);
        actions = nullptr;
        continue;
      }
      compact = nullptr;
      const auto *action = std::get_if<Action>(&row.value);
      if (action && !action->icon.empty()) {
        if (!actions) {
          actions = new wxWrapSizer(wxHORIZONTAL, wxREMOVE_LEADING_SPACES);
          box->Add(actions, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(6));
        }
      } else {
        actions = nullptr;
      }
      AddRow(*box, row, actions);
    }
    if (collapse) {
      collapse->GetPane()->SetSizer(box);
      content->Add(collapse, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(8));
      collapse->Bind(wxEVT_COLLAPSIBLEPANE_CHANGED,
          [this, key = section.key, revision = bodyRevision_](wxCollapsiblePaneEvent &event) {
            if (revision != bodyRevision_) return;
            for (auto &item : sheet_.sections)
              if (item.key == key) item.collapsed = event.GetCollapsed();
            toggleSection_(key, event.GetCollapsed());
            body_->Layout();
            Layout();
            FitInside();
          });
    } else {
      content->Add(box, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(8));
    }
  }
  body_->SetSizer(content);
  GetSizer()->Insert(0, body_, 0, wxEXPAND);
  ResizeCompactRows();
  status_->SetLabel(rejected_ ? _("The property could not be changed.") : wxString{});
  status_->Show(rejected_);
  rejected_ = false;
  Layout();
  FitInside();
  Scroll(scrollX, scrollY);
  if (!focusedName.empty())
    if (auto *control = wxWindow::FindWindowByName(focusedName, body_)) control->SetFocus();
}

void Panel::ResizeCompactRows() {
  // Allow for the collapsible section and its inner margins before choosing a column count.
  const int available = GetClientSize().x - FromDIP(32);
  bool changed = false;
  for (auto *grid : compactRows_) {
    int cellWidth = 0;
    for (auto *item : grid->GetChildren()) cellWidth = std::max(cellWidth, item->CalcMin().x);
    if (!cellWidth) continue;
    const int columns = std::clamp((available + grid->GetHGap()) / (cellWidth + grid->GetHGap()),
                                   1, static_cast<int>(grid->GetItemCount()));
    if (grid->GetCols() != columns) {
      grid->SetCols(columns);
      grid->Layout();
      if (auto *pane = grid->GetContainingWindow()) {
        pane->InvalidateBestSize();
        pane->Layout();
      }
      changed = true;
    }
  }
  if (changed) {
    body_->InvalidateBestSize();
    Layout();
    FitInside();
  }
}

bool Panel::UpdateKeyedRows(const Sheet &next) {
  if (!toggleSection_ || !body_ || sheet_.generation != next.generation ||
      sheet_.sections.size() != next.sections.size()) return false;
  for (std::size_t i = 0; i < next.sections.size(); ++i) {
    const auto &before = sheet_.sections[i];
    const auto &after = next.sections[i];
    if (before.key != after.key || before.rows.size() != after.rows.size() ||
        before.collapsed != after.collapsed || before.label != after.label) return false;
    for (std::size_t j = 0; j < before.rows.size(); ++j) {
      const auto &a = before.rows[j];
      const auto &b = after.rows[j];
      const auto *oldChoice = std::get_if<ReferenceChoice>(&a.value);
      const auto *newChoice = std::get_if<ReferenceChoice>(&b.value);
      if (a.id != b.id || a.key != b.key || a.label != b.label ||
          a.compactGroup != b.compactGroup || a.compactLabel != b.compactLabel ||
          a.stepper != b.stepper || a.swatch.has_value() != b.swatch.has_value() ||
          std::holds_alternative<wxColour>(a.value) != std::holds_alternative<wxColour>(b.value) ||
          (oldChoice != nullptr) != (newChoice != nullptr) ||
          (oldChoice && newChoice && (oldChoice->options != newChoice->options ||
                                    HasChoicePlaceholder(*oldChoice) != HasChoicePlaceholder(*newChoice))) ||
          ((a.key.empty() || std::holds_alternative<Action>(a.value)) && a != b)) return false;
    }
  }
  for (std::size_t i = 0; i < next.sections.size(); ++i)
    for (std::size_t j = 0; j < next.sections[i].rows.size(); ++j) {
      const auto &before = sheet_.sections[i].rows[j];
      const auto &after = next.sections[i].rows[j];
      if (before == after) continue;
      const auto binding = std::ranges::find(keyedControls_, after.key, &KeyedControl::key);
      if (binding != keyedControls_.end()) SetKeyedControl(*binding->value, after, binding->stepper, binding->swatch);
    }
  title_->SetLabel(next.title);
  summary_->SetLabel(next.summary);
  summary_->SetToolTip(next.summary);
  summary_->Show(!next.summary.empty());
  status_->Hide();
  sheet_ = next;
  Layout();
  FitInside();
  return true;
}

void Panel::Submit(int id, const Value &value) {
  if (committing_) return;
  {
    wxON_BLOCK_EXIT_SET(committing_, false);
    committing_ = true;
    rejected_ = !commit_(id, value);
  }
  RequestRefresh();
}

void Panel::AddKeyedRow(wxWindow &parent, wxSizer &section, const Row &row) {
  const auto findRow = [this, key = row.key, revision = bodyRevision_]() -> const Row * {
    if (revision != bodyRevision_) return nullptr;
    for (const auto &group : sheet_.sections)
      for (const auto &item : group.rows)
        if (item.key == key) return &item;
    return nullptr;
  };
  const auto submit = [this, findRow, id = row.id](const Value &value) {
    if (const auto *current = findRow(); current && current->editable) Submit(id, value);
  };
  const bool compact = !row.compactGroup.empty();
  const auto add = [&](wxWindow *window) {
    section.Add(window, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(6));
  };
  if (std::holds_alternative<ReferenceChoice>(row.value)) {
    auto *choice = new wxChoice(&parent, wxID_ANY);
    choice->SetMinSize(FromDIP(wxSize(100, -1)));
    choice->SetName(wxString::FromUTF8(row.key));
    choice->Bind(wxEVT_CHOICE, [choice, findRow, submit](wxCommandEvent &event) {
      const auto *current = findRow();
      if (!current || !current->editable) return;
      const auto *references = std::get_if<ReferenceChoice>(&current->value);
      if (!references) return;
      const auto index = static_cast<std::size_t>(event.GetSelection() - HasChoicePlaceholder(*references));
      if (index < references->options.size() && references->options[index].id)
        submit(ReferenceSelection{*references->options[index].id});
      else SetKeyedControl(*choice, *current);
    });
    keyedControls_.push_back({row.key, choice});
    SetKeyedControl(*choice, row);
    add(new wxStaticText(&parent, wxID_ANY, row.label));
    add(choice);
    return;
  }
  if (const auto *color = std::get_if<wxColour>(&row.value)) {
    auto *picker = new wxColourPickerCtrl(&parent, wxID_ANY, *color);
    picker->SetName(wxString::FromUTF8(row.key));
    picker->Bind(wxEVT_COLOURPICKER_CHANGED, [submit](wxColourPickerEvent &event) { submit(event.GetColour()); });
    keyedControls_.push_back({row.key, picker});
    SetKeyedControl(*picker, row);
    add(new wxStaticText(&parent, wxID_ANY, row.label));
    add(picker);
    return;
  }
  auto *input = new wxTextCtrl(&parent, wxID_ANY, {}, wxDefaultPosition,
                                wxDefaultSize, wxTE_PROCESS_ENTER);
  input->SetName(wxString::FromUTF8(row.key));
  input->Bind(wxEVT_TEXT_ENTER, [input, findRow, submit](wxCommandEvent &) {
    const auto *current = findRow();
    if (current && current->editable && input->GetValue() != KeyedText(*current)) submit(input->GetValue());
  });
  input->Bind(wxEVT_CHAR_HOOK, [input, findRow, spin = compact && row.stepper, submit](wxKeyEvent &event) {
    if (event.GetKeyCode() == WXK_ESCAPE) {
      if (const auto *current = findRow()) input->ChangeValue(KeyedText(*current));
    } else if (spin && event.GetKeyCode() == WXK_UP) {
      submit(NumberStep{1});
    } else if (spin && event.GetKeyCode() == WXK_DOWN) {
      submit(NumberStep{-1});
    } else event.Skip();
  });
  wxSpinButton *arrows = nullptr;
  wxWindow *swatch = nullptr;
  if (compact) {
    auto *label = new wxStaticText(&parent, wxID_ANY, row.compactLabel);
    label->SetToolTip(row.label);
    section.Add(label, 0, wxALIGN_CENTER_HORIZONTAL);
    auto *line = new wxBoxSizer(wxHORIZONTAL);
    input->SetMinSize(FromDIP(wxSize(40, -1)));
    line->Add(input, 1, wxEXPAND);
    if (row.stepper) {
      arrows = new wxSpinButton(&parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_VERTICAL);
      arrows->SetName(wxString::FromUTF8(row.key + ".step"));
      arrows->SetRange(-1, 1);
      arrows->SetValue(0);
#ifdef __WXGTK__
      // GTK places its arrow targets side by side, as in the other numeric fields.
      const int arrowWidth = FromDIP(48);
#else
      const int arrowWidth = -1;
#endif
      arrows->SetMinSize(wxSize(arrowWidth, input->GetBestSize().GetHeight()));
      const auto spin = [submit](wxSpinEvent &event, int direction) {
        event.Veto();
        submit(NumberStep{direction});
      };
      arrows->Bind(wxEVT_SPIN_UP, [spin](wxSpinEvent &event) { spin(event, 1); });
      arrows->Bind(wxEVT_SPIN_DOWN, [spin](wxSpinEvent &event) { spin(event, -1); });
      line->Add(arrows, 0, wxEXPAND);
    }
    section.Add(line, 0, wxEXPAND);
  } else {
    add(new wxStaticText(&parent, wxID_ANY, row.label));
    if (row.swatch) {
      auto *line = new wxBoxSizer(wxHORIZONTAL);
      swatch = new wxPanel(&parent, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(30, 18)), wxBORDER_SIMPLE);
      swatch->SetName(wxString::FromUTF8(row.key + ".swatch"));
      line->Add(swatch, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
      line->Add(input, 1, wxEXPAND);
      section.Add(line, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(6));
    } else {
      add(input);
    }
  }
  keyedControls_.push_back({row.key, input, arrows, swatch});
  SetKeyedControl(*input, row, arrows, swatch);
}

void Panel::AddRow(wxSizer &section, const Row &row, wxSizer *actions) {
  const auto submit = [this, id = row.id, generation = sheet_.generation,
                       revision = bodyRevision_](const Value &value) {
    if (generation == sheet_.generation && revision == bodyRevision_) Submit(id, value);
  };
  auto *parent = static_cast<wxStaticBoxSizer &>(section).GetStaticBox();
  const auto add = [&](wxWindow *window) {
    section.Add(window, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(6));
  };
  if (const auto *action = std::get_if<Action>(&row.value)) {
    wxButton *button;
    if (actions) {
      button = CreateOutlineAction(parent, wxID_ANY, row.label, action->icon);
      actions->Add(button, 0, wxRIGHT, FromDIP(4));
    } else {
      button = new wxButton(parent, wxID_ANY, row.label);
      add(button);
    }
    button->Enable(row.editable);
    if (!row.reason.empty()) button->SetToolTip(row.reason);
    button->Bind(wxEVT_BUTTON, [submit](wxCommandEvent &) { submit(Action{}); });
    return;
  }
  if (!row.key.empty() && toggleSection_) {
    AddKeyedRow(*parent, section, row);
    return;
  }
  if (const auto *value = std::get_if<bool>(&row.value)) {
    auto *checkbox = new wxCheckBox(parent, wxID_ANY, row.label);
    checkbox->SetValue(*value);
    checkbox->Enable(row.editable);
    checkbox->Bind(wxEVT_CHECKBOX, [submit](wxCommandEvent &e) { submit(e.IsChecked()); });
    add(checkbox);
    return;
  }
  auto *label = new wxStaticText(parent, wxID_ANY, row.label,
      wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
  label->SetToolTip(row.label);
  const auto inlineRow = [&] {
    auto *line = new wxBoxSizer(wxHORIZONTAL);
    line->Add(label, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
    section.Add(line, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(6));
    return line;
  };
  if (const auto *number = std::get_if<double>(&row.value)) {
    AddNumber(parent, *inlineRow(), row, *number, submit);
    return;
  }
  if (const auto *color = std::get_if<wxColour>(&row.value)) {
    auto *control = new wxColourPickerCtrl(parent, wxID_ANY, *color);
    control->SetMinSize(wxSize(FromDIP(66), control->GetBestSize().y));
    control->SetName(row.label);
    control->SetToolTip(row.label);
    control->Enable(row.editable);
    control->Bind(wxEVT_COLOURPICKER_CHANGED,
                  [submit](wxColourPickerEvent &e) { submit(e.GetColour()); });
    inlineRow()->Add(control, 0, wxALIGN_CENTER_VERTICAL);
    return;
  }
  add(label);
  if (const auto *choice = std::get_if<Choice>(&row.value)) {
    auto *control = new wxChoice(parent, wxID_ANY);
    for (const auto &label : choice->options) control->Append(label);
    control->SetSelection(choice->selected);
    control->Enable(row.editable);
    control->Bind(wxEVT_CHOICE, [control, submit](wxCommandEvent &) {
      Choice value{{}, control->GetSelection()};
      submit(value);
    });
    add(control);
    return;
  }
  if (const auto *font = std::get_if<Font>(&row.value); font && row.editable) {
    auto *control = new DocumentFontChoice(parent, font->reference);
    control->SetName(row.label);
    control->SetFaceStyle(font->bold, font->italic);
    control->SetCommitHandler([control, submit, bold = font->bold, italic = font->italic] {
      submit(Font{control->GetReference(), bold, italic});
    });
    add(control);
    return;
  }
  const wxString initial = std::holds_alternative<Font>(row.value)
          ? wxString::FromUTF8(std::get<Font>(row.value).reference)
          : KeyedText(row);
  const long style = row.editable ? wxTE_PROCESS_ENTER : wxTE_READONLY;
  auto *control = new wxTextCtrl(parent, wxID_ANY, initial, wxDefaultPosition,
      row.multiline ? FromDIP(wxSize(140, 72)) : wxDefaultSize,
      style | (row.multiline ? wxTE_MULTILINE : 0));
  control->SetName(row.label);
  control->SetMinSize(FromDIP(wxSize(110, -1)));
  if (row.editable) {
    control->SetToolTip(_("Press Enter to apply or Esc to cancel."));
    control->Bind(wxEVT_TEXT_ENTER, [control, initial, submit](wxCommandEvent &) {
      const auto value = control->GetValue();
      if (value != initial) submit(value);
    });
    control->Bind(wxEVT_CHAR_HOOK, [control, initial](wxKeyEvent &e) {
      if (e.GetKeyCode() == WXK_ESCAPE) control->ChangeValue(initial);
      else e.Skip();
    });
  }
  add(control);
}
} // namespace gui::properties
