// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "projectutils.h"
#include <fstream>
#include <iterator>
#include <map>
#include <wx/artprov.h>
#include <wx/bmpbndl.h>
#include <wx/settings.h>

namespace gui {
inline wxBitmapBundle LoadOutlineIcon(const std::string &name,
                                     const wxArtID &fallback = wxART_MISSING_IMAGE) {
  static wxString previousColor;
  static std::map<std::string, wxBitmapBundle> icons;
  const auto color = wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT)
                         .GetAsString(wxC2S_HTML_SYNTAX);
  if (previousColor != color) {
    icons.clear();
    previousColor = color;
  }
  if (const auto it = icons.find(name); it != icons.end()) return it->second;

  const auto path = ProjectUtils::ResolveResourcePath(
      std::filesystem::path("icons") / "outline" / (name + ".svg"));
  const wxSize size(16, 16);
  if (std::ifstream file(path, std::ios::binary); file) {
    const std::string bytes((std::istreambuf_iterator<char>(file)), {});
    auto svg = wxString::FromUTF8(bytes);
    svg.Replace("currentColor", color);
    const auto bundle = wxBitmapBundle::FromSVG(svg.utf8_str().data(), size);
    if (bundle.IsOk()) return icons.emplace(name, bundle).first->second;
  }
  return wxArtProvider::GetBitmapBundle(fallback, wxART_TOOLBAR, size);
}
} // namespace gui
