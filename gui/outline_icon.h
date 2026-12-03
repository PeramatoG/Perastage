// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "projectutils.h"
#include <fstream>
#include <iterator>
#include <map>
#include <wx/artprov.h>
#include <wx/bmpbndl.h>
#include <wx/bmpbuttn.h>
#include <wx/settings.h>

namespace gui {
inline wxBitmapBundle LoadOutlineIcon(const std::string &name,
                                     const wxArtID &fallback = wxART_MISSING_IMAGE,
                                     const wxColour &tint = wxNullColour) {
  static wxString previousColor;
  static std::map<std::pair<std::string, wxString>, wxBitmapBundle> icons;
  const auto color = wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT)
                         .GetAsString(wxC2S_HTML_SYNTAX);
  if (previousColor != color) {
    icons.clear();
    previousColor = color;
  }
  const auto tintColor = tint.IsOk() ? tint.GetAsString(wxC2S_HTML_SYNTAX) : color;
  const auto key = std::pair{name, tintColor};
  if (const auto it = icons.find(key); it != icons.end()) return it->second;

  const auto path = ProjectUtils::ResolveResourcePath(
      std::filesystem::path("icons") / "outline" / (name + ".svg"));
  const wxSize size(16, 16);
  if (std::ifstream file(path, std::ios::binary); file) {
    const std::string bytes((std::istreambuf_iterator<char>(file)), {});
    auto svg = wxString::FromUTF8(bytes);
    svg.Replace("currentColor", tintColor);
    const auto bundle = wxBitmapBundle::FromSVG(svg.utf8_str().data(), size);
    if (bundle.IsOk()) return icons.emplace(key, bundle).first->second;
  }
  return wxArtProvider::GetBitmapBundle(fallback, wxART_TOOLBAR, size);
}

inline wxBitmapButton *CreateOutlineAction(wxWindow *parent, wxWindowID id,
                                           const wxString &label,
                                           const std::string &icon,
                                           const wxArtID &fallback = wxART_MISSING_IMAGE) {
  const wxSize size = parent->FromDIP(wxSize(30, 30));
  auto *button = new wxBitmapButton(parent, id, LoadOutlineIcon(icon, fallback),
                                    wxDefaultPosition, size, wxBU_EXACTFIT);
  button->SetMinSize(size);
  button->SetMaxSize(size);
  button->SetName(label);
  button->SetToolTip(label);
  return button;
}
} // namespace gui
