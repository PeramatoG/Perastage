/* This file is part of Perastage. License: GPL-3.0-or-later. */
#include "patch/break_editor.h"
#include <wx/wx.h>

namespace gui::patching {
using namespace dmx_patch;
namespace {
wxString Text(const std::string &text) { return wxString::FromUTF8(text); }
}
wxString Blocked() { return _("Select fixtures with the same unambiguous DMX break."); }
wxString Unsafe() { return _("Automatic placement needs known single-break footprints. Edit DMX breaks manually."); }
wxString Label(const BreakChoice &choice, size_t total) {
  auto text = _("DMX Break") + " " + Text(perastage::patch::DisplayBreak(choice.id));
  if (choice.supported != total)
    text += wxString::Format(" (%zu/%zu)", choice.supported, total);
  else if (!choice.editable) text += " (" + _("Invalid") + ")";
  return text;
}
wxString Summary(const FixtureBreaks &view) {
  wxString result;
  auto add = [&](wxString line) {
    if (!result.empty()) result += "\n";
    result += line;
  };
  for (const auto &choice : SelectBreaks({view}).choices) {
    const auto &r = view.rows.at(choice.id);
    auto text = Label(choice, 1) + "   ";
    if (r.duplicate) text += _("Duplicate break ID");
    else if (r.invalid) text += _("Invalid address");
    else text += r.address.empty() ? _("Unassigned") : Text(r.address);
    if (r.width) {
      if (!r.address.empty() && !r.overflow && *r.width > 1) {
        const auto start = perastage::patch::ParseFixturePatchAddress(r.address);
        text += wxString::Format("-%d", start->channel + *r.width - 1);
      }
      text += wxString::Format("   %d ch", *r.width);
    } else text += "   " + _("The GDTF DMX footprint is unknown or unresolved.");
    if (r.unexpected) text += "   " + _("Break absent from mode");
    if (r.overflow) text += "   " + _("DMX footprint exceeds this universe");
    if (r.overlap) text += "   " + _("DMX overlap");
    add(text);
  }
  for (const auto &entry : view.unmapped)
    add(_("Invalid break ID") + "   " + Text(entry.breakId.value_or("") + " / " + entry.value));
  return result;
}

void BreakFields::Add(wxWindow *host, wxFlexGridSizer *grid, FixtureBreaks initial,
                      const wxString &u, const wxString &c) {
  title = new wxStaticText(host, wxID_ANY, _("DMX Break"));
  selector = new wxChoice(host, wxID_ANY);
  selector->SetName(title->GetLabel());
  grid->Add(title, 0, wxALIGN_CENTER_VERTICAL);
  grid->Add(selector, 1, wxEXPAND);
  auto field = [&](const wxString &label) {
    grid->Add(new wxStaticText(host, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    auto *input = new wxTextCtrl(host, wxID_ANY);
    input->SetMinSize(wxSize(host->FromDIP(90), -1));
    grid->Add(input, 1, wxEXPAND);
    return input;
  };
  uni = field(u);
  ch = field(c);
  selector->Bind(wxEVT_CHOICE, [this](wxCommandEvent &e) {
    pending = Values();
    choices.current = e.GetSelection();
    selected = choices.Selected()->id;
    Display();
  });
  Accept(initial);
}
void BreakFields::Display() {
  const auto *choice = choices.Selected();
  const bool enabled = choice && choice->editable;
  uni->Enable(enabled);
  ch->Enable(enabled);
  Pair values;
  if (choice) {
    selected = choice->id;
    if (pending.contains(selected)) values = pending.at(selected);
    else if (!choices.visible && choice->address.empty() && enabled) values = {"0", "0"};
    else if (!choice->mixedAddress) {
      if (auto parsed = perastage::patch::ParseFixturePatchAddress(choice->address))
        values = {std::to_string(parsed->universe), std::to_string(parsed->channel)};
    }
  }
  const wxString hint = !enabled ? Blocked() : choice->mixedAddress ? _("Mixed") : _("Unassigned");
  for (auto *input : {uni, ch}) {
    input->SetHint(hint);
    input->SetToolTip(enabled ? _("Enter 0/0 to unpatch this break.") : Blocked());
  }
  uni->ChangeValue(Text(values.first));
  ch->ChangeValue(Text(values.second));
}
BreakFields::Pair BreakFields::Read() const {
  return {uni->GetValue().utf8_string(), ch->GetValue().utf8_string()};
}
std::map<std::string, BreakFields::Pair> BreakFields::Values() const {
  auto edits = pending;
  if (!selected.empty() && choices.Selected() && choices.Selected()->editable) {
    const auto pair = Read();
    const auto &old = choices.Selected()->mixedAddress ? std::string{} : choices.Selected()->address;
    const bool unchangedEmpty = old.empty() &&
        (pair == Pair{} || (!choices.visible && pair == Pair{"0", "0"}));
    if (unchangedEmpty || old == pair.first + "." + pair.second) edits.erase(selected);
    else edits[selected] = pair;
  }
  return edits;
}
bool BreakFields::Dirty() const { return !Values().empty(); }
std::optional<perastage::patch::BreakEdits> BreakFields::Edits() const {
  perastage::patch::BreakEdits edits;
  for (const auto &[id, pair] : Values()) {
    const auto &[u, c] = pair;
    if (pair == Pair{} || (u == "0" && c == "0")) edits[id] = "";
    else {
      auto value = u + "." + c;
      if (!perastage::patch::ParseFixturePatchAddress(value)) return {};
      edits[id] = value;
    }
  }
  return edits;
}
bool BreakFields::Stage(Fixture &fixture) const {
  auto edits = Edits();
  if (!edits) return false;
  const auto result = perastage::patch::PrepareBreakEdits(fixture, view.declared, *edits);
  if (!result) return false;
  fixture.address = result.primary;
  fixture.dmxAddresses = result.addresses;
  return true;
}
void BreakFields::Accept(const FixtureBreaks &next) {
  pending.clear();
  view = next;
  ForSelection({view});
}
void BreakFields::SelectMode(const FixtureBreaks &next) {
  pending = Values();
  view = next;
  ForSelection({view});
}
void BreakFields::ForSelection(const std::vector<FixtureBreaks> &views) {
  choices = SelectBreaks(views, selected);
  selector->Clear();
  for (const auto &choice : choices.choices) {
    wxString text = Label(choice, views.size());
    if (choice.mixedWidth) text += " (" + _("Mixed") + ")";
    else if (choice.width) text += wxString::Format(" (%d ch)", *choice.width);
    selector->Append(text);
  }
  if (choices.Selected()) selector->SetSelection(choices.current);
  else { selector->Append(_("Invalid break ID")); selector->SetSelection(0); }
  selector->Show(choices.visible);
  title->Show(choices.visible);
  selector->SetToolTip(views.size() == 1 ? Summary(view) : _("DMX Break"));
  selector->GetParent()->Layout();
  Display();
}
} // namespace gui::patching
