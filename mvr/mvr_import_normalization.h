// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

#include "mvr_identifier_preservation.h"
#include "mvr_import_types.h"
#include "mvr_publication_repair.h"
#include <tinyxml2.h>
#include <string_view>

namespace mvr::normalization {
using Element = tinyxml2::XMLElement;

inline bool Blank(const char *text) {
  return !text || std::string_view(text).find_first_not_of(" \t\r\n") == std::string_view::npos;
}

// Unknown attributes, nested content and explicit network settings are data.
inline bool Placeholder(const Element &node, bool network) {
  for (auto *attr = node.FirstAttribute(); attr; attr = attr->Next())
    if (!network || std::string_view(attr->Name()) != "geometry" || !Blank(attr->Value()))
      return false;
  for (auto *child = node.FirstChild(); child; child = child->NextSibling())
    if (!child->ToText() || !Blank(child->Value())) return false;
  return true;
}

inline void Normalize(Element &scene, const MvrImportOptions &options,
                      MvrImportResult &result) {
  publication::Findings repairs;
  const auto visit = [&](auto &&self, Element &node) -> void {
    const std::string_view kind = node.Name();
    // Only descend into standard scene hierarchy, never opaque extensions.
    if (kind != "Scene" && kind != "Layers" && kind != "Layer" && kind != "ChildList" &&
        kind != "GroupObject" && kind != "Truss" && kind != "Support" && kind != "Fixture" &&
        kind != "SceneObject" && kind != "VideoScreen" && kind != "Projector") return;
    auto record = [&](const char *code, const char *field, const std::string &action,
                      const Element *source) {
      tinyxml2::XMLPrinter original(nullptr, true);
      if (source) source->Accept(&original);
      publication::Note(repairs, node.Name(), node.Attribute("uuid") ? node.Attribute("uuid") : "",
                        field, action, source ? original.CStr() : "[absent]",
                        MvrExportDiagnosticImpact::DataSubstituted);
      result.diagnostics.push_back({code, repairs.back().technicalDetail});
    };
    if (kind == "Fixture" || kind == "Support" || kind == "Truss") {
      const auto clean = [&](const char *container, const char *name, bool network) {
        auto *parent = node.FirstChildElement(container);
        if (!parent || parent->NextSiblingElement(container)) return;
        for (auto *child = parent->FirstChildElement(name); child;) {
          auto *next = child->NextSiblingElement(name);
          if (Placeholder(*child, network)) {
            record(network ? "empty_network" : "empty_protocol", name,
                   "Removed empty placeholder", child);
            parent->DeleteChild(child);
          }
          child = next;
        }
      };
      clean("Addresses", "Network", true);
      if (kind == "Fixture") clean("Protocols", "Protocol", false);
    }
    if (kind == "Fixture" && options.sourceKind != MvrImportSourceKind::ProjectRestore) {
      auto *text = node.FirstChildElement("FixtureID");
      auto *number = node.FirstChildElement("FixtureIDNumeric");
      const auto simple = [](const Element *field) {
        return !field || (!field->FirstAttribute() && !field->NextSiblingElement(field->Name()) &&
            (!field->FirstChild() || (field->FirstChild()->ToText() && !field->FirstChild()->NextSibling())));
      };
      if (simple(text) && simple(number)) {
        const auto numeric = mvr_identifiers::ReadOptionalInteger(node, "FixtureIDNumeric");
        const auto textual = mvr_identifiers::ReadOptionalInteger(node, "FixtureID");
        auto write = [&](Element *field, const char *name, int value, const char *code) {
          record(code, name, "Set to " + std::to_string(value), field);
          if (!field) {
            field = node.GetDocument()->NewElement(name);
            node.InsertEndChild(field);
          }
          field->SetText(value);
        };
        if (numeric.value_or(0) > 0) {
          const bool missing = !text || Blank(text->GetText()) || (textual && *textual <= 0);
          if (missing && options.completeFixtureIds)
            write(text, "FixtureID", *numeric, "fixture_id_completed");
          else if (!missing && options.normalizeFixtureIdConflicts && textual != numeric)
            write(text, "FixtureID", *numeric, "fixture_id_conflict");
        } else {
          const std::string raw = number && number->GetText() ? number->GetText() : "";
          // An out-of-range nonnegative integer is valid MVR. Preserve its
          // spelling even when the editor uses the text ID for selection.
          const bool lexical = mvr_identifiers::IsIntegerLexical(raw);
          const bool negative = raw.find('-') != std::string::npos;
          const bool wide = !numeric && lexical && !negative;
          if (!wide && options.completeFixtureIds && textual.value_or(0) > 0)
            write(number, "FixtureIDNumeric", *textual, "fixture_id_completed");
          else if (number && (!lexical || (options.completeFixtureIds && negative)))
            write(number, "FixtureIDNumeric", 0, "fixture_id_invalid");
        }
      }
    }
    for (auto *child = node.FirstChildElement(); child; child = child->NextSiblingElement())
      self(self, *child);
  };
  visit(visit, scene);
  publication::RetainDisclosure(result.scene, repairs);
}
} // namespace mvr::normalization
