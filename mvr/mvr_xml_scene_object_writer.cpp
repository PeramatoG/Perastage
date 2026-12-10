/*
 * This file is part of Perastage.
 * Copyright (C) 2026 Luisma Peramato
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
#include "mvr_xml_scene_object_writer.h"
#include "mvr_matrix_precision.h"

#include "matrixutils.h"

#include <tinyxml2.h>

namespace mvr_xml_serialization {

namespace {
// Required identifier fields include empty strings and zero; optional presence matters.
void AppendIdentifiers(tinyxml2::XMLDocument &document, tinyxml2::XMLElement *parent,
                       const std::string &text, int numeric, std::optional<int> unit) {
  auto *id = document.NewElement("FixtureID");
  id->SetText(text.c_str());
  parent->InsertEndChild(id);
  auto *number = document.NewElement("FixtureIDNumeric");
  number->SetText(numeric);
  parent->InsertEndChild(number);
  if (unit) {
    auto *element = document.NewElement("UnitNumber");
    element->SetText(*unit);
    parent->InsertEndChild(element);
  }
}
void AppendAddresses(tinyxml2::XMLDocument &document, tinyxml2::XMLElement *parent,
                     const std::optional<FixtureDmxAddresses> &assignments) {
  if (assignments) {
    auto *addresses = document.NewElement("Addresses");
    for (const auto &entry : assignments->entries) {
      auto *address = document.NewElement("Address");
      if (entry.breakId) address->SetAttribute("break", entry.breakId->c_str());
      address->SetText(entry.value.c_str());
      addresses->InsertEndChild(address);
    }
    for (const auto &entry : assignments->networks) {
      auto *network = document.NewElement("Network");
      network->SetAttribute("geometry", entry.geometry.c_str());
      const std::pair<const char *, const std::optional<std::string> *> attributes[] = {
          {"ipv4", &entry.ipv4}, {"subnetmask", &entry.subnetmask},
          {"ipv6", &entry.ipv6}, {"dhcp", &entry.dhcp}, {"hostname", &entry.hostname}};
      for (const auto &[name, value] : attributes)
        if (*value) network->SetAttribute(name, (*value)->c_str());
      addresses->InsertEndChild(network);
    }
    parent->InsertEndChild(addresses);
  }
}
} // namespace

// Appends one standard MVR Fixture node in the established child order.
void AppendFixture(tinyxml2::XMLDocument &document,
                   tinyxml2::XMLElement *parent, const FixtureValues &values) {
  tinyxml2::XMLElement *fixture = document.NewElement("Fixture");
  fixture->SetAttribute("uuid", values.uuid.c_str());
  fixture->SetAttribute("name", values.name.c_str());

  auto addInt = [&](const char *name, int value, bool present = false) {
    if (value != 0 || present) {
      tinyxml2::XMLElement *element = document.NewElement(name);
      element->SetText(std::to_string(value).c_str());
      fixture->InsertEndChild(element);
    }
  };
  auto addString = [&](const char *name, const std::string &value) {
    if (!value.empty()) {
      tinyxml2::XMLElement *element = document.NewElement(name);
      element->SetText(value.c_str());
      fixture->InsertEndChild(element);
    }
  };

  tinyxml2::XMLElement *matrix = document.NewElement("Matrix");
  matrix->SetText(MatrixUtils::FormatMatrix(values.matrix).c_str());
  fixture->InsertEndChild(matrix);
  addString("Classing", values.classing);
  addString("GDTFSpec", values.gdtfSpec);
  addString("GDTFMode", values.gdtfMode);
  addString("Focus", values.focus);
  if (values.dmxInvertPan)
    addString("DMXInvertPan", "true");
  if (values.dmxInvertTilt)
    addString("DMXInvertTilt", "true");
  addString("Position", values.position);
  addString("Function", values.function);
  AppendIdentifiers(document, fixture, values.fixtureId, values.fixtureIdNumeric, values.unitNumber);
  AppendAddresses(document, fixture, values.dmxAddresses);
  if (!values.dmxAddresses && values.absoluteDmxAddress.has_value()) {
    tinyxml2::XMLElement *addresses = document.NewElement("Addresses");
    tinyxml2::XMLElement *address = document.NewElement("Address");
    address->SetAttribute("break", 0);
    address->SetText(std::to_string(*values.absoluteDmxAddress).c_str());
    addresses->InsertEndChild(address);
    fixture->InsertEndChild(addresses);
  }
  addString("Color", values.color);
  addInt("CustomIdType", values.customIdType, values.customIdTypePresent);
  addInt("CustomId", values.customId, values.customIdPresent);
  parent->InsertEndChild(fixture);
}

namespace {

// Creates a standard object element with resolved identity attributes.
tinyxml2::XMLElement *CreateObject(tinyxml2::XMLDocument &document,
                                   const char *nodeName,
                                   const ObjectValues &values) {
  tinyxml2::XMLElement *object = document.NewElement(nodeName);
  if (!values.uuid.empty())
    object->SetAttribute("uuid", values.uuid.c_str());
  if (!values.name.empty())
    object->SetAttribute("name", values.name.c_str());
  return object;
}

// Appends a standard text child when the resolved value is non-empty.
void AppendText(tinyxml2::XMLDocument &document, tinyxml2::XMLElement *parent,
                const char *nodeName, const std::string &value) {
  if (value.empty())
    return;
  tinyxml2::XMLElement *element = document.NewElement(nodeName);
  element->SetText(value.c_str());
  parent->InsertEndChild(element);
}

// Appends a resolved standard Geometry3D node and matrix.
void AppendGeometry(tinyxml2::XMLDocument &document,
                    tinyxml2::XMLElement *geometries,
                    const GeometryValues &values) {
  tinyxml2::XMLElement *geometry = document.NewElement("Geometry3D");
  geometry->SetAttribute("fileName", values.fileName.c_str());
  if (!values.geometryType.empty())
    geometry->SetAttribute("geometryType", values.geometryType.c_str());
  tinyxml2::XMLElement *matrix = document.NewElement("Matrix");
  matrix->SetText(MatrixUtils::FormatMatrix(values.matrix).c_str());
  geometry->InsertEndChild(matrix);
  geometries->InsertEndChild(geometry);
}

// Appends a resolved standard Symbol node and matrix.
void AppendSymbol(tinyxml2::XMLDocument &document,
                  tinyxml2::XMLElement *geometries,
                  const SymbolValues &values) {
  tinyxml2::XMLElement *symbol = document.NewElement("Symbol");
  symbol->SetAttribute("uuid", values.uuid.c_str());
  symbol->SetAttribute("symdef", values.symdef.c_str());
  tinyxml2::XMLElement *matrix = document.NewElement("Matrix");
  matrix->SetText(MatrixUtils::FormatMatrix(values.matrix).c_str());
  symbol->InsertEndChild(matrix);
  geometries->InsertEndChild(symbol);
}

// Appends all resolved geometry references beneath a Geometries node.
void AppendGeometryReferences(tinyxml2::XMLDocument &document,
                              tinyxml2::XMLElement *parent,
                              const std::vector<GeometryReference> &values,
                              bool emitEmpty) {
  if (values.empty() && !emitEmpty)
    return;
  tinyxml2::XMLElement *geometries = document.NewElement("Geometries");
  for (const GeometryReference &value : values) {
    if (value.geometry)
      AppendGeometry(document, geometries, *value.geometry);
    else if (value.symbol)
      AppendSymbol(document, geometries, *value.symbol);
  }
  parent->InsertEndChild(geometries);
}

} // namespace

// Appends one resolved standard MVR Truss node in established child order.
void AppendTruss(tinyxml2::XMLDocument &document, tinyxml2::XMLElement *parent,
                 const TrussValues &values) {
  tinyxml2::XMLElement *truss = CreateObject(document, "Truss", values.object);
  AppendText(document, truss, "Matrix",
             MatrixUtils::FormatMatrix(values.matrix));
  AppendText(document, truss, "Classing", values.object.classing);
  AppendText(document, truss, "Position", values.position);
  AppendGeometryReferences(document, truss, values.geometries, false);
  AppendText(document, truss, "Function", values.function);
  AppendText(document, truss, "GDTFSpec", values.gdtfSpec);
  AppendText(document, truss, "GDTFMode", values.gdtfMode);
  AppendAddresses(document, truss, values.dmxAddresses);
  AppendIdentifiers(document, truss, values.fixtureId, values.fixtureIdNumeric, values.unitNumber);
  if (values.customIdTypePresent || values.customIdType != 0)
    AppendText(document, truss, "CustomIdType", std::to_string(values.customIdType));
  if (values.customIdPresent || values.customId != 0)
    AppendText(document, truss, "CustomId", std::to_string(values.customId));
  parent->InsertEndChild(truss);
}

// Appends one resolved standard MVR Support node in established child order.
void AppendSupport(tinyxml2::XMLDocument &document,
                   tinyxml2::XMLElement *parent, const SupportValues &values) {
  tinyxml2::XMLElement *support =
      CreateObject(document, "Support", values.object);
  AppendText(document, support, "Matrix",
             MatrixUtils::FormatMatrix(values.matrix));
  AppendText(document, support, "Classing", values.object.classing);
  AppendText(document, support, "Position", values.position);
  std::vector<GeometryReference> references;
  for (const GeometryValues &geometry : values.geometries)
    references.push_back({geometry, std::nullopt});
  AppendGeometryReferences(document, support, references,
                           values.emitEmptyGeometries);
  AppendText(document, support, "Function", values.function);
  AppendText(document, support, "ChainLength",
             std::to_string(values.chainLength));
  AppendText(document, support, "GDTFSpec", values.gdtfSpec);
  AppendText(document, support, "GDTFMode", values.gdtfMode);
  AppendAddresses(document, support, values.dmxAddresses);
  AppendIdentifiers(document, support, values.fixtureId, values.fixtureIdNumeric, values.unitNumber);
  for (const auto &[name, value] : {std::pair{"CustomIdType", values.customIdType},
                                    std::pair{"CustomId", values.customId}})
    if (value) AppendText(document, support, name, std::to_string(*value));
  parent->InsertEndChild(support);
}

namespace {
void AppendOptionalText(tinyxml2::XMLDocument &document, tinyxml2::XMLElement *parent,
                        const char *name, const std::optional<std::string> &value) {
  if (!value) return;
  auto *element = document.NewElement(name);
  element->SetText(value->c_str());
  parent->InsertEndChild(element);
}

void AppendVideoSources(tinyxml2::XMLDocument &document, tinyxml2::XMLElement *parent,
                        const std::vector<MvrVideoSource> &sources) {
  for (const auto &source : sources) {
    auto *element = document.NewElement("Source");
    element->SetAttribute("type", MvrVideoSourceName(source.type));
    element->SetAttribute("linkedGeometry", source.linkedGeometry.c_str());
    element->SetText(source.value.c_str());
    parent->InsertEndChild(element);
  }
}

void AppendVideo(tinyxml2::XMLDocument &document, tinyxml2::XMLElement *object,
                 const SceneObjectValues &values) {
  const auto &video = *values.video;
  if (values.kind == SceneObjectKind::VideoScreen) {
    if (video.sources) {
      auto *sources = document.NewElement("Sources");
      AppendVideoSources(document, sources, *video.sources);
      object->InsertEndChild(sources);
    }
    AppendOptionalText(document, object, "Function", video.function);
  } else {
    auto *projections = document.NewElement("Projections");
    for (const auto &projection : video.projections) {
      auto *element = document.NewElement("Projection");
      AppendVideoSources(document, element, projection.sources);
      for (const auto &scaling : projection.scaling) {
        auto *scale = document.NewElement("ScaleHandeling");
        if (scaling) scale->SetAttribute("Enum", MvrProjectionScaleName(*scaling));
        element->InsertEndChild(scale);
      }
      projections->InsertEndChild(element);
    }
    object->InsertEndChild(projections);
  }
  AppendOptionalText(document, object, "GDTFSpec", video.gdtfSpec);
  AppendOptionalText(document, object, "GDTFMode", video.gdtfMode);
  if (video.castShadow) AppendText(document, object, "CastShadow", *video.castShadow ? "true" : "false");
  AppendAddresses(document, object, video.addresses);
  AppendOptionalText(document, object, "FixtureID", values.fixtureId);
  for (const auto &[name, value] : {std::pair{"FixtureIDNumeric", video.fixtureIdNumeric},
      std::pair{"UnitNumber", video.unitNumber}, std::pair{"CustomIdType", video.customIdType},
      std::pair{"CustomId", video.customId}})
    if (value) AppendText(document, object, name, std::to_string(*value));
}
} // namespace

void AppendSceneObject(tinyxml2::XMLDocument &document,
                       tinyxml2::XMLElement *parent,
                       const SceneObjectValues &values) {
  auto *object = CreateObject(document, MvrSceneObjectType(values.kind), values.object);
  AppendText(document, object, "Matrix", MatrixUtils::FormatMatrix(values.matrix));
  AppendText(document, object, "Classing", values.object.classing);
  AppendGeometryReferences(document, object, values.geometries,
                           values.kind != SceneObjectKind::SceneObject);
  if (values.video)
    AppendVideo(document, object, values);
  else if (values.kind == SceneObjectKind::SceneObject)
    AppendIdentifiers(document, object, values.fixtureId, values.fixtureIdNumeric, values.unitNumber);
  parent->InsertEndChild(object);
}

// Creates the standard Layers container.
tinyxml2::XMLElement *CreateLayers(tinyxml2::XMLDocument &document) {
  return document.NewElement("Layers");
}

// Appends a standard Layer containing an already-populated ChildList.
void AppendLayer(tinyxml2::XMLDocument &document, tinyxml2::XMLElement *layers,
                 const ObjectValues &values, tinyxml2::XMLElement *childList,
                 const Layer &owner) {
  tinyxml2::XMLElement *layer = CreateObject(document, "Layer", values);
  if (!mvr::CanonicalMatrixIsIdentity(owner.transform, owner.matrixSource))
    AppendText(document, layer, "Matrix",
               mvr::FormatCanonicalMatrix(owner.transform, owner.matrixSource));
  layer->InsertEndChild(childList);
  layers->InsertEndChild(layer);
}

// Appends a standard GroupObject with matrix and the required ChildList.
void AppendGroupObject(tinyxml2::XMLDocument &document,
                       tinyxml2::XMLElement *parent, const ObjectValues &values,
                       const Matrix &matrix, tinyxml2::XMLElement *childList) {
  tinyxml2::XMLElement *group = CreateObject(document, "GroupObject", values);
  AppendText(document, group, "Matrix", MatrixUtils::FormatMatrix(matrix));
  AppendText(document, group, "Classing", values.classing);
  group->InsertEndChild(childList);
  parent->InsertEndChild(group);
}

// Creates an unattached standard ChildList.
tinyxml2::XMLElement *CreateChildList(tinyxml2::XMLDocument &document) {
  return document.NewElement("ChildList");
}

} // namespace mvr_xml_serialization
