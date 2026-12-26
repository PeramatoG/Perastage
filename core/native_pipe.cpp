#include "native_pipe.h"
#include "primitive_mesh.h"
#include "runtime_storage.h"
#include "uuidutils.h"
#include <bit>
#include <mutex>
#include <unordered_map>

namespace rigging {
std::string PipeKey(const PipeParameters &p) {
  auto key = [](float mm) {
    return std::to_string(std::bit_cast<uint32_t>(mm));
  };
  return "pipe_v1_" + key(p.lengthMm) + "_" + key(p.diameterMm) + "_" +
         key(p.wallMm.value_or(0));
}

namespace {
struct Asset {
  std::shared_ptr<void> lease;
  std::string path;
};

// Build the four surfaces independently so the rims have sharp normals.
primitive_mesh::PrimitiveMeshData PipeMesh(const PipeParameters &p) {
  const float r = p.diameterMm / 2000, length = p.lengthMm / 1000;
  if (!p.wallMm) {
    auto mesh = primitive_mesh::BuildCylinderMesh(
        r, r, length, primitive_mesh::CylinderAxis::X);
    for (size_t i = 0; i < mesh.positions.size(); i += 3)
      mesh.positions[i] += length / 2;
    // The primitive's original Y-axis winding is reversed in X space.
    for (size_t i = 0; i < mesh.indices.size(); i += 3)
      std::swap(mesh.indices[i], mesh.indices[i + 1]);
    return mesh;
  }
  primitive_mesh::PrimitiveMeshData mesh;
  const float inner = r - *p.wallMm / 1000;
  const auto surface = [&](float x0, float r0, float x1, float r1) {
    constexpr int steps = 32;
    const auto base = mesh.positions.size() / 3;
    for (int i = 0; i < steps; ++i) {
      const float angle = 6.28318530718f * i / steps;
      const float c = std::cos(angle), s = std::sin(angle);
      mesh.positions.insert(mesh.positions.end(),
                            {x0, r0 * c, r0 * s, x1, r1 * c, r1 * s});
      const auto a = static_cast<uint16_t>(base + 2 * i);
      const auto b = static_cast<uint16_t>(base + 2 * ((i + 1) % steps));
      const auto d = static_cast<uint16_t>(a + 1);
      const auto e = static_cast<uint16_t>(b + 1);
      mesh.indices.insert(mesh.indices.end(), {a, b, d, d, b, e});
    }
  };
  surface(0, r, length, r);
  surface(length, inner, 0, inner);
  surface(length, r, length, inner);
  surface(0, inner, 0, r);
  return mesh;
}

// Only live scenes, clipboard copies and undo snapshots retain generated files.
std::shared_ptr<Asset> Acquire(const PipeParameters &p,
                               const std::string &key) {
  static std::mutex mutex;
  static std::unordered_map<std::string, std::weak_ptr<Asset>> cache;
  std::lock_guard lock(mutex);
  if (auto existing = cache[key].lock())
    return existing;
  std::erase_if(cache,
                [](const auto &entry) { return entry.second.expired(); });
  runtime_storage::TemporaryWorkspace workspace("pipe");
  if (!workspace.IsValid())
    return {};
  auto asset = std::make_shared<Asset>();
  asset->path = PathUtils::PathToUtf8(workspace.Path() / (key + ".glb"));
  auto mesh = PipeMesh(p);
  if (!primitive_mesh::WriteGlb(mesh, asset->path))
    return {};
  asset->lease = workspace.TransferToSceneLease();
  cache[key] = asset;
  return asset;
}

PipeResult Build(Truss t, PipeParameters p) {
  if (!p.Valid())
    return {{}, PipeError::InvalidDimensions};
  for (auto axis : {t.transform.o, t.transform.u, t.transform.v, t.transform.w})
    for (float x : axis)
      if (!std::isfinite(x))
        return {{}, PipeError::InvalidPose};
  t.perastageTypeKey = PipeKey(p);
  auto asset = Acquire(p, t.perastageTypeKey);
  if (!asset)
    return {{}, PipeError::ResourceFailure};
  t.generatedResourceLease = asset;
  t.nativePipe = p;
  t.tubeDiameterMm = p.diameterMm;
  t.tubeWallMm = p.wallMm;
  t.lengthMm = p.lengthMm;
  t.widthMm = t.heightMm = p.diameterMm;
  float r = p.diameterMm / 2;
  t.localGeometryBounds = GeometryBounds{{0, -r, -r}, {p.lengthMm, r, r}};
  t.dimensionSource = Truss::DimensionSource::GeometryDerived;
  t.crossSectionType = "Tube";
  t.crossSection.clear();
  t.sourceRepresentation = Truss::GeometryRepresentation::NativePerastage;
  t.sourceGeometryMatrix = {};
  t.sourceGeometryType.clear();
  t.perastageAuxGdtfArchivePath.clear();
  t.gdtfSpec.clear();
  t.modelFile.clear();
  t.boundGdtfMetadata.reset();
  t.gdtfMode = "Default";
  t.symbolFile = asset->path;
  return {std::move(t)};
}
} // namespace

PipeResult PreparePipe(PipeParameters p, Matrix pose, std::string name,
                       std::string layer, std::string position) {
  Truss t;
  t.uuid = GenerateUuid();
  t.name = std::move(name);
  t.layer = std::move(layer);
  t.positionName = std::move(position);
  t.model = "Lighting Pipe";
  t.manufacturer = "Perastage";
  t.transform = pose;
  return Build(std::move(t), p);
}

PipeResult ResizePipe(const Truss &source, PipeParameters p) {
  if (!source.nativePipe || source.dmxAddresses)
    return {{}, PipeError::NotNative};
  return Build(source, p);
}
} // namespace rigging
