/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include <wx/bitmap.h>
#include <wx/gdicmn.h>
#include <string_view>
#include <wx/image.h>
#include <wx/richtext/richtextbuffer.h>

#include "LayoutCollection.h"
#include "viewer2dpdfexporter.h"

namespace layouttext {
inline constexpr auto kInstalledFontReferenceProperty = "PerastageFontReference";
bool LoadRichTextBufferFromString(wxRichTextBuffer &buffer,
                                  const wxString &content);
wxString SaveRichTextBufferToString(wxRichTextBuffer &buffer);

void NormalizeLegacyTextColors(wxRichTextBuffer &buffer);
bool HasLightInk(const wxRichTextBuffer &buffer);

// Extract document-point data; output paper mapping belongs to the PDF adapter.
LayoutTextExportData BuildLayoutTextExportData(
    const layouts::LayoutTextDefinition &text);

wxImage RenderTextImage(const layouts::LayoutTextDefinition &text,
                        const wxSize &renderSize, const wxSize &logicalSize,
                        double renderScale, bool includeOutline = false);
wxBitmap RenderFontSample(wxRichTextParagraphLayoutBox &content, wxRichTextRange range,
                          const wxRichTextAttr &baseStyle, std::string_view family,
                          const wxSize &size);

} // namespace layouttext
