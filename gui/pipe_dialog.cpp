#include "pipe_dialog.h"
#include "native_pipe.h"
#include <wx/dialog.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

namespace gui {
std::optional<Truss> PromptPipe(wxWindow *parent, const Truss *original) {
  wxDialog dialog(parent, wxID_ANY, _("Lighting pipe"));
  const PipeParameters p =
      original ? *original->nativePipe : PipeParameters{3000, 50};
  auto *layout = new wxBoxSizer(wxVERTICAL);
  auto *grid = new wxFlexGridSizer(2, 6, 12);
  auto field = [&](const wxString &label, std::optional<float> value) {
    grid->Add(new wxStaticText(&dialog, wxID_ANY, label), 0,
              wxALIGN_CENTER_VERTICAL);
    auto *input =
        new wxTextCtrl(&dialog, wxID_ANY,
                       value ? wxString::Format("%.9g", *value) : wxString());
    grid->Add(input);
    return input;
  };
  auto *length = field(_("Length (mm)"), p.lengthMm);
  auto *diameter = field(_("Outer diameter (mm)"), p.diameterMm);
  auto *wall = field(_("Wall thickness (mm, optional)"), p.wallMm);
  layout->Add(grid, 0, wxALL, 12);
  layout->Add(dialog.CreateSeparatedButtonSizer(wxOK | wxCANCEL), 0,
              wxALL | wxEXPAND, 8);
  dialog.SetSizerAndFit(layout);
  while (dialog.ShowModal() == wxID_OK) {
    auto number = [](wxTextCtrl *text) {
      double value;
      return text->GetValue().ToDouble(&value) ? static_cast<float>(value)
                                               : 0.f;
    };
    PipeParameters dimensions{number(length), number(diameter)};
    if (!wall->IsEmpty())
      dimensions.wallMm = number(wall);
    if (!dimensions.Valid()) {
      wxMessageBox(_("Check pipe dimensions. Wall thickness must be positive "
                     "and less than the radius."),
                   _("Lighting pipe"), wxOK | wxICON_WARNING, parent);
      continue;
    }
    auto result = original
                      ? rigging::ResizePipe(*original, dimensions)
                      : rigging::PreparePipe(dimensions, {}, "PIPE", {}, {});
    if (result)
      return std::move(result.instance);
    wxMessageBox(_("Could not prepare pipe geometry."), _("Lighting pipe"),
                 wxOK | wxICON_ERROR, parent);
    break;
  }
  return {};
}
} // namespace gui
