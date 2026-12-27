#include "primitive_mesh.h"
#include "primitive_model_resources.h"
#include "filesystem_path_utils.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace mvr {
namespace {

constexpr const char *kSphereToken = "primitive:sphere";
constexpr const char *kCubeToken = "primitive:cube";
constexpr const char *kCylinderToken = "primitive:cylinder";
constexpr const char *kSphereArchiveName = "perastage_primitive_sphere.glb";
constexpr const char *kCubeArchiveName = "perastage_primitive_cube.glb";
constexpr const char *kCylinderArchiveName = "perastage_primitive_cylinder.glb";

std::string NormalizeLower(std::string value) {
  value.erase(value.begin(),
              std::find_if(value.begin(), value.end(), [](unsigned char c) {
                return !std::isspace(c);
              }));
  value.erase(std::find_if(value.rbegin(), value.rend(),
                           [](unsigned char c) { return !std::isspace(c); })
                  .base(),
              value.end());
  std::replace(value.begin(), value.end(), '\\', '/');
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

bool IsSphereRef(const std::string &normalized) {
  return normalized.rfind(kSphereToken, 0) == 0 ||
         normalized.find("perastage_primitive_sphere.glb") != std::string::npos ||
         normalized.find("perastage_primitive_sphere.obj") != std::string::npos ||
         normalized.find("primitive_sphere_") != std::string::npos;
}

bool IsCubeRef(const std::string &normalized) {
  return normalized.rfind(kCubeToken, 0) == 0 ||
         normalized.find("perastage_primitive_cube.glb") != std::string::npos ||
         normalized.find("perastage_primitive_cube.obj") != std::string::npos ||
         normalized.find("primitive_cube_") != std::string::npos;
}

bool IsCylinderRef(const std::string &normalized) {
  return normalized.rfind(kCylinderToken, 0) == 0 ||
         normalized.find("perastage_primitive_cylinder.glb") != std::string::npos ||
         normalized.find("primitive_cylinder_") != std::string::npos;
}

std::string SanitizeUuidForFileName(const std::string &objectUuid) {
  std::string out;
  out.reserve(objectUuid.size());
  for (char ch : objectUuid) {
    if (std::isalnum(static_cast<unsigned char>(ch)))
      out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    else
      out.push_back('_');
  }
  return out;
}

using primitive_mesh::PrimitiveMeshData;
using primitive_mesh::CylinderAxis;
using primitive_mesh::BuildCylinderMesh;
using primitive_mesh::WriteGlb;
PrimitiveMeshData BuildCubeMesh() {
  PrimitiveMeshData mesh;
  mesh.positions = {
      // -Z face
      -0.5f, -0.5f, -0.5f, 0.5f,  -0.5f, -0.5f, 0.5f,  0.5f,  -0.5f, -0.5f, 0.5f,
      -0.5f,
      // +Z face
      -0.5f, -0.5f, 0.5f,  0.5f,  -0.5f, 0.5f,  0.5f,  0.5f,  0.5f,  -0.5f, 0.5f,
      0.5f,
      // -Y face
      -0.5f, -0.5f, -0.5f, -0.5f, -0.5f, 0.5f,  0.5f,  -0.5f, 0.5f,  0.5f,  -0.5f,
      -0.5f,
      // +X face
      0.5f,  -0.5f, -0.5f, 0.5f,  -0.5f, 0.5f,  0.5f,  0.5f,  0.5f,  0.5f,  0.5f,
      -0.5f,
      // +Y face
      -0.5f, 0.5f,  -0.5f, 0.5f,  0.5f,  -0.5f, 0.5f,  0.5f,  0.5f,  -0.5f, 0.5f,
      0.5f,
      // -X face
      -0.5f, -0.5f, -0.5f, -0.5f, 0.5f,  -0.5f, -0.5f, 0.5f,  0.5f,  -0.5f, -0.5f,
      0.5f,
  };
  mesh.indices = {
      0, 2, 1,   0, 3, 2,    // -Z
      4, 5, 6,   4, 6, 7,    // +Z
      8, 9, 10,  8, 10, 11,  // -Y
      12, 14, 13, 12, 15, 14, // +X
      16, 18, 17, 16, 19, 18, // +Y
      20, 22, 21, 20, 23, 22, // -X
  };
  return mesh;
}

PrimitiveMeshData BuildSphereMesh() {
  PrimitiveMeshData mesh;
  constexpr int kRings = 12;
  constexpr int kSegments = 24;
  constexpr float kRadius = 0.5f;
  constexpr float kPi = 3.14159265358979323846f;

  mesh.positions.reserve(static_cast<size_t>((kRings + 1) * (kSegments + 1) * 3));
  mesh.indices.reserve(static_cast<size_t>(kRings * kSegments * 6));

  for (int ring = 0; ring <= kRings; ++ring) {
    const float v = static_cast<float>(ring) / static_cast<float>(kRings);
    const float phi = v * kPi;
    const float z = std::cos(phi) * kRadius;
    const float ringRadius = std::sin(phi) * kRadius;
    for (int segment = 0; segment <= kSegments; ++segment) {
      const float u = static_cast<float>(segment) / static_cast<float>(kSegments);
      const float theta = u * 2.0f * kPi;
      mesh.positions.push_back(std::cos(theta) * ringRadius);
      mesh.positions.push_back(std::sin(theta) * ringRadius);
      mesh.positions.push_back(z);
    }
  }

  for (int ring = 0; ring < kRings; ++ring) {
    for (int segment = 0; segment < kSegments; ++segment) {
      const uint16_t i0 =
          static_cast<uint16_t>(ring * (kSegments + 1) + segment);
      const uint16_t i1 = static_cast<uint16_t>(i0 + kSegments + 1);
      const uint16_t i2 = static_cast<uint16_t>(i0 + 1);
      const uint16_t i3 = static_cast<uint16_t>(i1 + 1);

      mesh.indices.insert(mesh.indices.end(), {i0, i1, i2});
      mesh.indices.insert(mesh.indices.end(), {i2, i1, i3});
    }
  }

  return mesh;
}

PrimitiveMeshData BuildCylinderMesh() {
  return BuildCylinderMesh(0.5f, 0.5f, 1.0f, CylinderAxis::Y);
}

float ParsePositiveNumber(const std::string &text, float fallback) {
  if (text.empty())
    return fallback;
  try {
    const float value = std::stof(text);
    return std::isfinite(value) && value > 0.0f ? value : fallback;
  } catch (...) {
    return fallback;
  }
}

void ParseCylinderTokenDimensions(const std::string &token, float &topRadius,
                                  float &bottomRadius, float &height,
                                  CylinderAxis &axis) {
  topRadius = 0.5f;
  bottomRadius = 0.5f;
  height = 1.0f;
  axis = CylinderAxis::Y;

  const std::string normalized = NormalizeLower(token);
  if (normalized.rfind(kCylinderToken, 0) != 0)
    return;

  const size_t separator = normalized.find(';');
  if (separator == std::string::npos || separator + 1 >= normalized.size())
    return;

  std::stringstream ss(normalized.substr(separator + 1));
  std::string field;
  while (std::getline(ss, field, ';')) {
    const size_t equalPos = field.find('=');
    if (equalPos == std::string::npos)
      continue;
    const std::string key = field.substr(0, equalPos);
    const std::string value = field.substr(equalPos + 1);
    if (key == "top") {
      topRadius = ParsePositiveNumber(value, topRadius);
    } else if (key == "bottom") {
      bottomRadius = ParsePositiveNumber(value, bottomRadius);
    } else if (key == "height") {
      height = ParsePositiveNumber(value, height);
    } else if (key == "axis") {
      if (value == "x")
        axis = CylinderAxis::X;
      else if (value == "y")
        axis = CylinderAxis::Y;
      else if (value == "z")
        axis = CylinderAxis::Z;
    }
  }

  // Perastage stores explicit primitive:cylinder dimensions in millimeters.
  // Some legacy/internal paths may still provide meters. Normalize to meters:
  // treat clearly large values as millimeters.
  const float largestDimension = std::max({topRadius, bottomRadius, height});
  if (largestDimension > 20.0f) {
    constexpr float kMillimetersPerMeter = 1000.0f;
    topRadius /= kMillimetersPerMeter;
    bottomRadius /= kMillimetersPerMeter;
    height /= kMillimetersPerMeter;
  }
}

} // namespace

bool ResolvePrimitiveTokenFromModelRef(const std::string &modelRef,
                                       std::string &outPrimitiveToken) {
  const std::string normalized = NormalizeLower(modelRef);
  if (IsSphereRef(normalized)) {
    outPrimitiveToken = kSphereToken;
    return true;
  }
  if (IsCubeRef(normalized)) {
    outPrimitiveToken = kCubeToken;
    return true;
  }
  if (IsCylinderRef(normalized)) {
    outPrimitiveToken = kCylinderToken;
    return true;
  }
  return false;
}

std::string PrimitiveArchivePathForToken(const std::string &primitiveToken) {
  const std::string normalized = NormalizeLower(primitiveToken);
  if (normalized.rfind(kSphereToken, 0) == 0)
    return kSphereArchiveName;
  if (normalized.rfind(kCubeToken, 0) == 0)
    return kCubeArchiveName;
  if (normalized.rfind(kCylinderToken, 0) == 0)
    return kCylinderArchiveName;
  return {};
}

std::string PrimitiveArchivePathForToken(const std::string &primitiveToken,
                                         const std::string &objectUuid) {
  const std::string normalized = NormalizeLower(primitiveToken);
  const std::string suffix = SanitizeUuidForFileName(objectUuid);
  if (suffix.empty())
    return PrimitiveArchivePathForToken(primitiveToken);
  if (normalized.rfind(kSphereToken, 0) == 0)
    return "primitive_sphere_" + suffix + ".glb";
  if (normalized.rfind(kCubeToken, 0) == 0)
    return "primitive_cube_" + suffix + ".glb";
  if (normalized.rfind(kCylinderToken, 0) == 0)
    return "primitive_cylinder_" + suffix + ".glb";
  return {};
}

// Only the exact generated mesh can establish primitive identity without metadata.
bool IsCanonicalCubeResource(const fs::path &path) {
  static const auto cube = primitive_mesh::EncodeGlb(BuildCubeMesh());
  std::error_code error;
  if (cube.empty() || fs::file_size(path, error) != cube.size() || error)
    return false;
  std::ifstream input(path, std::ios::binary);
  std::vector<uint8_t> bytes(cube.size());
  return input.read(reinterpret_cast<char *>(bytes.data()),
                    static_cast<std::streamsize>(bytes.size())) &&
         bytes == cube && input.peek() == std::char_traits<char>::eof();
}

bool WritePrimitiveModelForToken(const std::string &primitiveToken,
                                 const std::string &outputPath) {
  const std::string normalized = NormalizeLower(primitiveToken);
  if (IsCubeRef(normalized))
    return WriteGlb(BuildCubeMesh(), outputPath);
  if (IsSphereRef(normalized))
    return WriteGlb(BuildSphereMesh(), outputPath);
  if (IsCylinderRef(normalized)) {
    float topRadius = 0.5f;
    float bottomRadius = 0.5f;
    float height = 1.0f;
    CylinderAxis axis = CylinderAxis::Z;
    if (normalized.rfind(kCylinderToken, 0) == 0)
      ParseCylinderTokenDimensions(primitiveToken, topRadius, bottomRadius, height, axis);
    return WriteGlb(BuildCylinderMesh(topRadius, bottomRadius, height, axis), outputPath);
  }
  return false;
}

} // namespace mvr
