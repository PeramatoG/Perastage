#pragma once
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

namespace primitive_mesh {
namespace fs = std::filesystem;
struct PrimitiveMeshData {
  std::vector<float> positions;
  std::vector<uint16_t> indices;
};

enum class CylinderAxis {
  X,
  Y,
  Z,
};

inline PrimitiveMeshData BuildCylinderMesh(float topRadius, float bottomRadius,
                                    float height, CylinderAxis axis) {
  PrimitiveMeshData mesh;
  constexpr int kSegments = 32;
  constexpr float kPi = 3.14159265358979323846f;
  mesh.positions.reserve(static_cast<size_t>(kSegments * 6 + 2) * 3);
  mesh.indices.reserve(static_cast<size_t>(kSegments) * 12);

  const float halfHeight = 0.5f * height;

  auto appendAxisPosition = [&](float axial, float radialA, float radialB) {
    if (axis == CylinderAxis::X) {
      mesh.positions.insert(mesh.positions.end(), {axial, radialA, radialB});
    } else if (axis == CylinderAxis::Y) {
      mesh.positions.insert(mesh.positions.end(), {radialA, axial, radialB});
    } else {
      mesh.positions.insert(mesh.positions.end(), {radialA, radialB, axial});
    }
  };

  // Side vertices (separate from cap vertices to keep hard normals on edges).
  const uint16_t sideBase = 0;
  for (int i = 0; i < kSegments; ++i) {
    const float a = static_cast<float>(i) * 2.0f * kPi /
                    static_cast<float>(kSegments);
    const float xTop = topRadius * std::cos(a);
    const float yTop = topRadius * std::sin(a);
    const float xBottom = bottomRadius * std::cos(a);
    const float yBottom = bottomRadius * std::sin(a);
    appendAxisPosition(halfHeight, xTop, yTop);
    appendAxisPosition(-halfHeight, xBottom, yBottom);
  }
  for (int i = 0; i < kSegments; ++i) {
    const uint16_t top0 = static_cast<uint16_t>(sideBase + i * 2);
    const uint16_t bot0 = static_cast<uint16_t>(sideBase + i * 2 + 1);
    const uint16_t top1 =
        static_cast<uint16_t>(sideBase + ((i + 1) % kSegments) * 2);
    const uint16_t bot1 =
        static_cast<uint16_t>(sideBase + ((i + 1) % kSegments) * 2 + 1);
    // Keep counter-clockwise winding for outward normals in the right-handed MVR space.
    mesh.indices.insert(mesh.indices.end(), {top0, bot1, bot0, top0, top1, bot1});
  }

  // Top cap vertices.
  const uint16_t topCapBase = static_cast<uint16_t>(mesh.positions.size() / 3);
  for (int i = 0; i < kSegments; ++i) {
    const float a = static_cast<float>(i) * 2.0f * kPi /
                    static_cast<float>(kSegments);
    appendAxisPosition(halfHeight, topRadius * std::cos(a), topRadius * std::sin(a));
  }
  const uint16_t topCenter = static_cast<uint16_t>(mesh.positions.size() / 3);
  appendAxisPosition(halfHeight, 0.0f, 0.0f);
  for (int i = 0; i < kSegments; ++i) {
    const uint16_t top0 = static_cast<uint16_t>(topCapBase + i);
    const uint16_t top1 = static_cast<uint16_t>(topCapBase + ((i + 1) % kSegments));
    mesh.indices.insert(mesh.indices.end(), {topCenter, top1, top0});
  }

  // Bottom cap vertices.
  const uint16_t bottomCapBase = static_cast<uint16_t>(mesh.positions.size() / 3);
  for (int i = 0; i < kSegments; ++i) {
    const float a = static_cast<float>(i) * 2.0f * kPi /
                    static_cast<float>(kSegments);
    appendAxisPosition(-halfHeight, bottomRadius * std::cos(a),
                       bottomRadius * std::sin(a));
  }
  const uint16_t bottomCenter = static_cast<uint16_t>(mesh.positions.size() / 3);
  appendAxisPosition(-halfHeight, 0.0f, 0.0f);
  for (int i = 0; i < kSegments; ++i) {
    const uint16_t bot0 = static_cast<uint16_t>(bottomCapBase + i);
    const uint16_t bot1 =
        static_cast<uint16_t>(bottomCapBase + ((i + 1) % kSegments));
    mesh.indices.insert(mesh.indices.end(), {bottomCenter, bot0, bot1});
  }

  return mesh;
}

inline void AppendU32(std::vector<uint8_t> &buffer, uint32_t value) {
  buffer.push_back(static_cast<uint8_t>(value & 0xFFu));
  buffer.push_back(static_cast<uint8_t>((value >> 8u) & 0xFFu));
  buffer.push_back(static_cast<uint8_t>((value >> 16u) & 0xFFu));
  buffer.push_back(static_cast<uint8_t>((value >> 24u) & 0xFFu));
}

inline void AppendBytes(std::vector<uint8_t> &buffer, const void *data, size_t size) {
  const auto *ptr = static_cast<const uint8_t *>(data);
  buffer.insert(buffer.end(), ptr, ptr + size);
}

inline std::vector<uint8_t> EncodeGlb(const PrimitiveMeshData &mesh) {
  if (mesh.positions.empty() || mesh.indices.empty())
    return {};

  float minX = mesh.positions[0], minY = mesh.positions[1], minZ = mesh.positions[2];
  float maxX = minX, maxY = minY, maxZ = minZ;
  for (size_t i = 0; i + 2 < mesh.positions.size(); i += 3) {
    minX = std::min(minX, mesh.positions[i]);
    minY = std::min(minY, mesh.positions[i + 1]);
    minZ = std::min(minZ, mesh.positions[i + 2]);
    maxX = std::max(maxX, mesh.positions[i]);
    maxY = std::max(maxY, mesh.positions[i + 1]);
    maxZ = std::max(maxZ, mesh.positions[i + 2]);
  }

  const uint32_t positionBytes = static_cast<uint32_t>(mesh.positions.size() * sizeof(float));
  std::vector<float> normals(mesh.positions.size(), 0.0f);
  for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
    const uint16_t ia = mesh.indices[i];
    const uint16_t ib = mesh.indices[i + 1];
    const uint16_t ic = mesh.indices[i + 2];
    const size_t a = static_cast<size_t>(ia) * 3u;
    const size_t b = static_cast<size_t>(ib) * 3u;
    const size_t c = static_cast<size_t>(ic) * 3u;
    if (c + 2 >= mesh.positions.size())
      continue;

    const float abx = mesh.positions[b] - mesh.positions[a];
    const float aby = mesh.positions[b + 1] - mesh.positions[a + 1];
    const float abz = mesh.positions[b + 2] - mesh.positions[a + 2];
    const float acx = mesh.positions[c] - mesh.positions[a];
    const float acy = mesh.positions[c + 1] - mesh.positions[a + 1];
    const float acz = mesh.positions[c + 2] - mesh.positions[a + 2];

    const float nx = aby * acz - abz * acy;
    const float ny = abz * acx - abx * acz;
    const float nz = abx * acy - aby * acx;
    normals[a] += nx;
    normals[a + 1] += ny;
    normals[a + 2] += nz;
    normals[b] += nx;
    normals[b + 1] += ny;
    normals[b + 2] += nz;
    normals[c] += nx;
    normals[c + 1] += ny;
    normals[c + 2] += nz;
  }
  for (size_t i = 0; i + 2 < normals.size(); i += 3) {
    const float len =
        std::sqrt(normals[i] * normals[i] + normals[i + 1] * normals[i + 1] +
                  normals[i + 2] * normals[i + 2]);
    if (len > 1e-8f) {
      normals[i] /= len;
      normals[i + 1] /= len;
      normals[i + 2] /= len;
    } else {
      normals[i] = 0.0f;
      normals[i + 1] = 0.0f;
      normals[i + 2] = 1.0f;
    }
  }
  const uint32_t normalBytes = static_cast<uint32_t>(normals.size() * sizeof(float));
  const uint32_t indexBytes = static_cast<uint32_t>(mesh.indices.size() * sizeof(uint16_t));

  std::vector<uint8_t> bin;
  bin.reserve(positionBytes + normalBytes + indexBytes + 8);
  AppendBytes(bin, mesh.positions.data(), positionBytes);
  while ((bin.size() % 4u) != 0u)
    bin.push_back(0u);
  const uint32_t normalOffset = static_cast<uint32_t>(bin.size());
  AppendBytes(bin, normals.data(), normalBytes);
  while ((bin.size() % 4u) != 0u)
    bin.push_back(0u);
  const uint32_t indexOffset = static_cast<uint32_t>(bin.size());
  AppendBytes(bin, mesh.indices.data(), indexBytes);
  while ((bin.size() % 4u) != 0u)
    bin.push_back(0u);
  const uint32_t totalBinBytes = static_cast<uint32_t>(bin.size());

  std::ostringstream json;
  json.imbue(std::locale::classic());
  json << "{"
       << "\"asset\":{\"version\":\"2.0\"},"
       << "\"buffers\":[{\"byteLength\":" << totalBinBytes << "}],"
       << "\"bufferViews\":["
       << "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":" << positionBytes
       << ",\"target\":34962},"
       << "{\"buffer\":0,\"byteOffset\":" << normalOffset
       << ",\"byteLength\":" << normalBytes << ",\"target\":34962},"
       << "{\"buffer\":0,\"byteOffset\":" << indexOffset
       << ",\"byteLength\":" << indexBytes << ",\"target\":34963}"
       << "],"
       << "\"accessors\":["
       << "{\"bufferView\":0,\"componentType\":5126,\"count\":"
       << (mesh.positions.size() / 3u)
       << ",\"type\":\"VEC3\",\"min\":[" << minX << "," << minY << "," << minZ
       << "],\"max\":[" << maxX << "," << maxY << "," << maxZ << "]},"
       << "{\"bufferView\":1,\"componentType\":5126,\"count\":"
       << (normals.size() / 3u) << ",\"type\":\"VEC3\"},"
       << "{\"bufferView\":2,\"componentType\":5123,\"count\":"
       << mesh.indices.size() << ",\"type\":\"SCALAR\"}"
       << "],"
       << "\"materials\":[{\"doubleSided\":true}],"
       << "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1},\"indices\":2,\"material\":0}]}],"
       << "\"nodes\":[{\"mesh\":0}],"
       << "\"scenes\":[{\"nodes\":[0]}],"
       << "\"scene\":0"
       << "}";

  std::string jsonText = json.str();
  while ((jsonText.size() % 4u) != 0u)
    jsonText.push_back(' ');

  const uint32_t jsonLen = static_cast<uint32_t>(jsonText.size());
  const uint32_t totalLen = 12u + 8u + jsonLen + 8u + totalBinBytes;

  std::vector<uint8_t> glb;
  glb.reserve(totalLen);
  AppendU32(glb, 0x46546C67u);
  AppendU32(glb, 2u);
  AppendU32(glb, totalLen);

  AppendU32(glb, jsonLen);
  AppendU32(glb, 0x4E4F534Au);
  AppendBytes(glb, jsonText.data(), jsonText.size());

  AppendU32(glb, totalBinBytes);
  AppendU32(glb, 0x004E4942u);
  AppendBytes(glb, bin.data(), bin.size());

  return glb;
}

inline bool WriteGlb(const PrimitiveMeshData &mesh, const std::string &outputPath) {
  const auto glb = EncodeGlb(mesh);
  if (glb.empty())
    return false;
  std::error_code ec;
  const fs::path output = PathUtils::PathFromUtf8(outputPath);
  if (output.has_parent_path())
    fs::create_directories(output.parent_path(), ec);

  std::ofstream out(output, std::ios::binary | std::ios::trunc);
  if (!out.is_open())
    return false;
  out.write(reinterpret_cast<const char *>(glb.data()),
            static_cast<std::streamsize>(glb.size()));
  out.close();
  return out.good();
}

} // namespace primitive_mesh
