#pragma once
#include "truss.h"
#include "uuidutils.h"
#include <algorithm>
#include <sstream>
#include <string_view>
#include <tinyxml2.h>

namespace mvr {
inline void CopySection(Truss &target, const Truss &source) {
  target.crossSectionType = source.crossSectionType;
  target.crossSection = source.crossSection;
  target.tubeDiameterMm = source.tubeDiameterMm;
  target.tubeWallMm = source.tubeWallMm;
}

inline void ApplyTrussDefinition(Truss &truss, const Truss &gdtfTruss) {
  truss.modelFile = gdtfTruss.modelFile;
  mvr::CopySection(truss, gdtfTruss);
  if (!gdtfTruss.symbolFile.empty())
    truss.symbolFile = gdtfTruss.symbolFile;
  if (!gdtfTruss.manufacturer.empty())
    truss.manufacturer = gdtfTruss.manufacturer;
  if (!gdtfTruss.model.empty())
    truss.model = gdtfTruss.model;
  if (!gdtfTruss.name.empty() && truss.name.empty())
    truss.name = gdtfTruss.name;
  if (gdtfTruss.lengthMm > 0.0f)
    truss.lengthMm = gdtfTruss.lengthMm;
  if (gdtfTruss.widthMm > 0.0f)
    truss.widthMm = gdtfTruss.widthMm;
  if (gdtfTruss.heightMm > 0.0f)
    truss.heightMm = gdtfTruss.heightMm;
  truss.localGeometryBounds = gdtfTruss.localGeometryBounds;
  truss.dimensionSource = gdtfTruss.dimensionSource;
  if (gdtfTruss.weightKg > 0.0f)
    truss.weightKg = gdtfTruss.weightKg;
}

inline void ApplyAuxiliaryTruss(Truss &truss, const Truss &sidecar,
                                bool hasGdtfMetadataAuthority) {
  if (!hasGdtfMetadataAuthority)
    mvr::CopySection(truss, sidecar);
  if (truss.manufacturer.empty())
    truss.manufacturer = sidecar.manufacturer;
  if (truss.model.empty())
    truss.model = sidecar.model;
  if (truss.lengthMm <= 0.0f)
    truss.lengthMm = sidecar.lengthMm;
  if (truss.widthMm <= 0.0f)
    truss.widthMm = sidecar.widthMm;
  if (truss.heightMm <= 0.0f)
    truss.heightMm = sidecar.heightMm;
  if (truss.weightKg <= 0.0f)
    truss.weightKg = sidecar.weightKg;
}

// Root provider, version and canonical instance lookup are checked by the
// reader. Require the authored mesh and (if present) tube metadata to agree
// independently.
inline bool RestorePipe(Truss &t, const tinyxml2::XMLElement &record,
                        const tinyxml2::XMLElement &node) {
  const auto *geos = node.FirstChildElement("Geometries");
  const auto *visual = geos ? geos->FirstChildElement() : nullptr;
  const auto &matrix = t.sourceGeometryMatrix;
  const Matrix identity;
  if (!node.Attribute("uuid") ||
      CanonicalizeUuid(node.Attribute("uuid")) != t.uuid || !geos ||
      geos->NextSiblingElement("Geometries") ||
      (visual && (visual->NextSiblingElement() ||
                  std::string_view(visual->Name()) != "Geometry3D")) ||
      matrix.o != identity.o || matrix.u != identity.u ||
      matrix.v != identity.v || matrix.w != identity.w ||
      (!t.gdtfSpec.empty() && t.gdtfMode != "Default"))
    return false;
  const bool hasDefinition =
      !t.gdtfSpec.empty() || !t.perastageAuxGdtfArchivePath.empty();
  auto number = [&](const char *name) {
    const char *raw = record.Attribute(name);
    if (!raw)
      return 0.f;
    std::string_view text(raw);
    if (text.size() > 32)
      return 0.f;
    float value = 0;
    std::istringstream input(raw);
    input.imbue(std::locale::classic());
    return (input >> std::noskipws >> value) && input.eof() ? value : 0.f;
  };
  PipeParameters p{number("lengthMm"), number("diameterMm")};
  if (record.Attribute("wallMm"))
    p.wallMm = number("wallMm");
  if (!record.Attribute("version", "1") ||
      record.NextSiblingElement("NativePipe") || !p.Valid() ||
      !t.localGeometryBounds || !t.sourceSymdefUuid.empty() || t.dmxAddresses ||
      t.crossSectionType != "Tube")
    return false;
  auto near = [](float a, float b) {
    return std::abs(a - b) <= std::max(0.001f, std::abs(b) * 0.0000005f);
  };
  if (hasDefinition &&
      (!t.tubeDiameterMm || !near(*t.tubeDiameterMm, p.diameterMm) ||
       p.wallMm.has_value() != t.tubeWallMm.has_value() ||
       (p.wallMm && !near(*t.tubeWallMm, *p.wallMm))))
    return false;
  const auto &b = *t.localGeometryBounds;
  float r = p.diameterMm / 2;
  if (!near(t.lengthMm, p.lengthMm) || !near(t.widthMm, p.diameterMm) ||
      !near(t.heightMm, p.diameterMm) || !near(b.minMm[0], 0) ||
      !near(b.maxMm[0], p.lengthMm) || !near(b.minMm[1], -r) ||
      !near(b.maxMm[1], r) || !near(b.minMm[2], -r) || !near(b.maxMm[2], r))
    return false;
  t.nativePipe = p;
  t.tubeDiameterMm = p.diameterMm;
  t.tubeWallMm = p.wallMm;
  return true;
}
} // namespace mvr
