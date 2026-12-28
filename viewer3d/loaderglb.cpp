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
#include "loaderglb.h"
#include "filesystem_path_utils.h"
#include "glb_validation.h"
#include <cstring>
#include <cmath>
#include "matrixutils.h"
#include <fstream>
#include <limits>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <wx/wx.h>
#include <wx/image.h>
#include <wx/mstream.h>
#include <wx/base64.h>
#include <optional>
#include <filesystem>

using json = nlohmann::json;

// glTF specification defines distances in meters whereas MVR expects
// millimeters. Apply a constant scale so that loaded meshes match the
// coordinate system used for 3DS files and the rest of the viewer.
static constexpr float GLB_TO_MVR_SCALE = 1000.0f;
namespace fs = std::filesystem;

struct GLBFile
{
    json doc;
    std::vector<unsigned char> binData;
};

static std::optional<GLBFile> ParseGLBFile(const std::string& path, std::string& error)
{
    std::ifstream file(PathUtils::PathFromUtf8(path), std::ios::binary);
    if (!file.is_open()) {
        error = "No se puede abrir el archivo";
        return std::nullopt;
    }

    constexpr size_t kMaxChunkSize = 100u * 1024u * 1024u;

    uint32_t magic = 0, version = 0, length = 0;
    if (!file.read(reinterpret_cast<char*>(&magic), 4) ||
        !file.read(reinterpret_cast<char*>(&version), 4) ||
        !file.read(reinterpret_cast<char*>(&length), 4)) {
        error = "Cabecera GLB incompleta";
        return std::nullopt;
    }
    if (magic != 0x46546C67 || version != 2) {
        error = "Formato GLB no reconocido";
        return std::nullopt;
    }

    file.seekg(0, std::ios::end);
    if (file.tellg() != static_cast<std::streampos>(length)) {
        error = "GLB length does not match file size";
        return std::nullopt;
    }
    file.seekg(12);
    std::string jsonText;
    std::vector<unsigned char> binData;

    while (file.tellg() < static_cast<std::streampos>(length)) {
        uint32_t chunkLength = 0, chunkType = 0;
        if (!file.read(reinterpret_cast<char*>(&chunkLength), 4) ||
            !file.read(reinterpret_cast<char*>(&chunkType), 4)) {
            error = "Cabecera de chunk GLB incompleta";
            return std::nullopt;
        }

        const auto chunkDataPos = file.tellg();
        if (chunkDataPos < 0) {
            error = "Chunk GLB con tamaño inválido";
            return std::nullopt;
        }
        const auto chunkDataOffset = static_cast<size_t>(chunkDataPos);
        if (chunkDataOffset > length) {
            error = "Chunk GLB con tamaño inválido";
            return std::nullopt;
        }
        const auto remainingBytes = static_cast<size_t>(length) - chunkDataOffset;
        if (chunkLength > remainingBytes) {
            error = "Chunk GLB con tamaño inválido";
            return std::nullopt;
        }

        if (chunkType == 0x4E4F534A) { // JSON
            if (chunkLength > kMaxChunkSize) {
                error = "Chunk GLB con tamaño inválido";
                return std::nullopt;
            }
            jsonText.resize(chunkLength);
            if (!file.read(jsonText.data(), chunkLength) ||
                static_cast<size_t>(file.gcount()) != chunkLength) {
                error = "Chunk GLB con tamaño inválido";
                return std::nullopt;
            }
        } else if (chunkType == 0x004E4942) { // BIN
            if (chunkLength > kMaxChunkSize) {
                error = "Chunk GLB con tamaño inválido";
                return std::nullopt;
            }
            binData.resize(chunkLength);
            if (!file.read(reinterpret_cast<char*>(binData.data()), chunkLength) ||
                static_cast<size_t>(file.gcount()) != chunkLength) {
                error = "Chunk GLB con tamaño inválido";
                return std::nullopt;
            }
        } else {
            if (!file.seekg(chunkLength, std::ios::cur)) {
                error = "Chunk GLB con tamaño inválido";
                return std::nullopt;
            }
        }
    }
    file.close();

    if (jsonText.empty() || binData.empty()) {
        error = "Chunks JSON/BIN ausentes";
        return std::nullopt;
    }

    json doc = json::parse(jsonText, [](int depth, json::parse_event_t, json&) {
        if (depth > 512) throw std::runtime_error("GLB JSON nesting limit");
        return true;
    }, false);
    if (doc.is_discarded()) {
        error = "JSON de escena inválido";
        return std::nullopt;
    }

    GLBFile result;
    result.doc = std::move(doc);
    result.binData = std::move(binData);
    return result;
}

static const auto readInt = glb::ReadIndex<int>;
static bool readFloat(const json& j, float& out) {
    if(!(j.is_number_float() || j.is_number_integer()))
        return false;
    out = j.get<float>();
    return true;
}

static std::array<float, 3> transformPoint(const Matrix& m, const std::array<float,3>& p) {
    return std::array<float,3>{
        (m.u[0]*p[0] + m.v[0]*p[1] + m.w[0]*p[2] + m.o[0]) * GLB_TO_MVR_SCALE,
        (m.u[1]*p[0] + m.v[1]*p[1] + m.w[1]*p[2] + m.o[1]) * GLB_TO_MVR_SCALE,
        (m.u[2]*p[0] + m.v[2]*p[1] + m.w[2]*p[2] + m.o[2]) * GLB_TO_MVR_SCALE
    };
}

static Matrix nodeMatrix(const json& node) {
    Matrix m = MatrixUtils::Identity();
    if(!node.is_object())
        return m;
    if(node.contains("matrix")) {
        const auto& arr = node["matrix"];
        if(arr.is_array() && arr.size() == 16) {
            std::array<float, 16> vals{};
            for(size_t i = 0; i < 16; ++i) {
                if(!readFloat(arr[i], vals[i]))
                    return m;
            }
            m.u = {vals[0], vals[1], vals[2]};
            m.v = {vals[4], vals[5], vals[6]};
            m.w = {vals[8], vals[9], vals[10]};
            m.o = {vals[12], vals[13], vals[14]};
        }
        return m;
    }

    std::array<float,3> t{0.f,0.f,0.f};
    std::array<float,3> s{1.f,1.f,1.f};
    std::array<float,4> r{0.f,0.f,0.f,1.f};

    if(node.contains("translation")) {
        const auto& tr = node["translation"];
        if(tr.is_array() && tr.size() >= 3) {
            float x = 0, y = 0, z = 0;
            if(readFloat(tr[0], x) && readFloat(tr[1], y) && readFloat(tr[2], z))
                t = {x, y, z};
        }
    }
    if(node.contains("scale")) {
        const auto& sc = node["scale"];
        if(sc.is_array() && sc.size() >= 3) {
            float x = 1, y = 1, z = 1;
            if(readFloat(sc[0], x) && readFloat(sc[1], y) && readFloat(sc[2], z))
                s = {x, y, z};
        }
    }
    if(node.contains("rotation")) {
        const auto& rot = node["rotation"];
        if(rot.is_array() && rot.size() >= 4) {
            float x = 0, y = 0, z = 0, w = 1;
            if(readFloat(rot[0], x) && readFloat(rot[1], y) && readFloat(rot[2], z) && readFloat(rot[3], w))
                r = {x, y, z, w};
        }
    }

    float x=r[0], y=r[1], z=r[2], w=r[3];
    float xx=x*x, yy=y*y, zz=z*z;
    float xy=x*y, xz=x*z, yz=y*z;
    float wx=w*x, wy=w*y, wz=w*z;

    std::array<float,3> col0{
        (1.f - 2.f*(yy + zz)) * s[0],
        (2.f*(xy + wz)) * s[0],
        (2.f*(xz - wy)) * s[0]
    };
    std::array<float,3> col1{
        (2.f*(xy - wz)) * s[1],
        (1.f - 2.f*(xx + zz)) * s[1],
        (2.f*(yz + wx)) * s[1]
    };
    std::array<float,3> col2{
        (2.f*(xz + wy)) * s[2],
        (2.f*(yz - wx)) * s[2],
        (1.f - 2.f*(xx + yy)) * s[2]
    };

    m.u = col0;
    m.v = col1;
    m.w = col2;
    m.o = t;
    return m;
}

static bool DecodeTextureImage(const GLBFile &file, const fs::path &glbDir,
                               const std::string &resourceRoot, int imageIndex, std::vector<unsigned char>& rgba,
                              int& width, int& height) {
    const auto &doc = file.doc;
    const auto &binData = file.binData;
    if (wxImage::FindHandler(wxBITMAP_TYPE_PNG) == nullptr)
        wxInitAllImageHandlers();
    if (!doc.contains("images") || !doc["images"].is_array() ||
        imageIndex < 0 || imageIndex >= static_cast<int>(doc["images"].size())) {
        return false;
    }
    const auto& image = doc["images"][imageIndex];
    const auto resolveBitmapType = [&](const json& imageNode) {
        if (!imageNode.contains("mimeType") || !imageNode["mimeType"].is_string())
            return wxBITMAP_TYPE_ANY;
        const std::string mime = imageNode["mimeType"].get<std::string>();
        if (mime == "image/png")
            return wxBITMAP_TYPE_PNG;
        if (mime == "image/jpeg" || mime == "image/jpg")
            return wxBITMAP_TYPE_JPEG;
        if (mime == "image/bmp")
            return wxBITMAP_TYPE_BMP;
        return wxBITMAP_TYPE_ANY;
    };
    wxImage wxImg;
    if (image.contains("bufferView")) {
        size_t byteOffset, byteLength, stride;
        if (!glb::View(doc, binData.size(), image["bufferView"], byteOffset, byteLength, stride) ||
            stride) return false;
        wxMemoryInputStream stream(binData.data() + byteOffset, byteLength);
        if (!wxImg.LoadFile(stream, resolveBitmapType(image)))
            return false;
    } else if (image.contains("uri") && image["uri"].is_string()) {
        const std::string uri = image["uri"].get<std::string>();
        if (uri.rfind("data:", 0) == 0) {
            const auto commaPos = uri.find(',');
            if (commaPos == std::string::npos)
                return false;
            const std::string encoded = uri.substr(commaPos + 1);
            const wxMemoryBuffer decoded = wxBase64Decode(encoded);
            if (decoded.IsEmpty())
                return false;
            wxMemoryInputStream stream(decoded.GetData(), decoded.GetDataLen());
            if (!wxImg.LoadFile(stream, resolveBitmapType(image)))
                return false;
        } else {
            const auto uriPath = PathUtils::ModelDependency(
                glbDir, uri, PathUtils::PathFromUtf8(resourceRoot), true);
            if (uriPath.empty()) return false;
            if (!wxImg.LoadFile(wxString::FromUTF8(PathUtils::PathToUtf8(uriPath))))
                return false;
        }
    } else {
        return false;
    }

    if (!wxImg.IsOk())
        return false;
    width = static_cast<int>(wxImg.GetWidth());
    height = static_cast<int>(wxImg.GetHeight());
    const unsigned char* rgb = wxImg.GetData();
    if (!rgb || width <= 0 || height <= 0 || width > 64000000 / height)
        return false;
    const unsigned char* alpha = wxImg.HasAlpha() ? wxImg.GetAlpha() : nullptr;
    rgba.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    for (int i = 0; i < width * height; ++i) {
        rgba[static_cast<size_t>(i) * 4u + 0u] = rgb[i * 3 + 0];
        rgba[static_cast<size_t>(i) * 4u + 1u] = rgb[i * 3 + 1];
        rgba[static_cast<size_t>(i) * 4u + 2u] = rgb[i * 3 + 2];
        rgba[static_cast<size_t>(i) * 4u + 3u] = alpha ? alpha[i] : 255u;
    }
    return true;
}

static void ApplyMaterial(const GLBFile &file, const fs::path &glbDir, const std::string &resourceRoot,
                          bool loadTextures, Mesh &outMesh, const json& prim) {
    const auto &doc = file.doc;
    if (!prim.contains("material") || !doc.contains("materials") ||
        !doc["materials"].is_array())
        return;
    int materialIndex = -1;
    if (!readInt(prim["material"], materialIndex) || materialIndex < 0 ||
        materialIndex >= static_cast<int>(doc["materials"].size()))
        return;
    const auto& material = doc["materials"][materialIndex];
    if (!material.contains("pbrMetallicRoughness"))
        return;
    const auto& pbr = material["pbrMetallicRoughness"];
    if (!outMesh.hasMaterialBaseColor && pbr.contains("baseColorFactor") &&
        pbr["baseColorFactor"].is_array() && pbr["baseColorFactor"].size() >= 3) {
        float r = 1.0f, g = 1.0f, b = 1.0f;
        if (readFloat(pbr["baseColorFactor"][0], r) &&
            readFloat(pbr["baseColorFactor"][1], g) &&
            readFloat(pbr["baseColorFactor"][2], b)) {
            outMesh.materialBaseColor = {
                std::clamp(r, 0.0f, 1.0f),
                std::clamp(g, 0.0f, 1.0f),
                std::clamp(b, 0.0f, 1.0f)};
            outMesh.hasMaterialBaseColor = true;
        }
    }
    if (!pbr.contains("baseColorTexture"))
        return;
    if (outMesh.textureWidth > 0)
        return;
    int textureIndex = -1;
    if (!pbr["baseColorTexture"].contains("index") ||
        !readInt(pbr["baseColorTexture"]["index"], textureIndex) ||
        textureIndex < 0 || !doc.contains("textures") ||
        !doc["textures"].is_array() ||
        textureIndex >= static_cast<int>(doc["textures"].size()))
        return;
    const auto& texture = doc["textures"][textureIndex];
    int imageIndex = -1;
    if (!texture.contains("source") || !readInt(texture["source"], imageIndex))
        return;

    std::vector<unsigned char> rgba;
    int width = 0;
    int height = 0;
    if (loadTextures && DecodeTextureImage(file, glbDir, resourceRoot, imageIndex, rgba, width, height)) {
        outMesh.textureRgba = std::move(rgba);
        outMesh.textureWidth = width;
        outMesh.textureHeight = height;
    }
}

static int TexCoordSet(const json &doc, const json& prim) {
    if (!prim.contains("material") || !doc.contains("materials") ||
        !doc["materials"].is_array())
        return 0;
    int materialIndex = -1;
    if (!readInt(prim["material"], materialIndex) || materialIndex < 0 ||
        materialIndex >= static_cast<int>(doc["materials"].size()))
        return 0;
    const auto& material = doc["materials"][materialIndex];
    if (!material.contains("pbrMetallicRoughness"))
        return 0;
    const auto& pbr = material["pbrMetallicRoughness"];
    if (!pbr.contains("baseColorTexture"))
        return 0;
    const auto& bct = pbr["baseColorTexture"];
    int texCoordSet = 0;
    if (bct.contains("texCoord"))
        readInt(bct["texCoord"], texCoordSet);
    return std::max(0, texCoordSet);
}

// Loads a GLB file into a mesh by concatenating all available primitives across scene nodes.
static bool DecodeGLB(const std::string& path, Mesh& outMesh, std::string* error,
                      bool loadTextures, const std::string &resourceRoot)
{
    std::string parseError;
    auto glbFile = ParseGLBFile(path, parseError);
    if (!glbFile) {
        if (error)
            *error = parseError;
        return false;
    }

    const json& doc = glbFile->doc;
    const auto& binData = glbFile->binData;

    if(!doc.contains("meshes")) {
        if (error) *error = "no meshes in glTF document";
        return false;
    }

    const auto glbDir = PathUtils::PathFromUtf8(path).parent_path();
    auto readPrimitive = [&](const json& prim, const Matrix& transform) -> bool {
        if (!prim.contains("attributes")) return false;
        const bool indexed = prim.contains("indices");
        const auto &attributes = prim["attributes"];
        glb::Accessor pos, idx, uv;
        if (!attributes.contains("POSITION") ||
            !glb::ReadAccessor(doc, binData.size(), attributes["POSITION"], "VEC3", 3, pos)) return false;
        if (indexed) {
            if (!glb::ReadAccessor(doc, binData.size(), prim["indices"], "SCALAR", 1, idx))
                return false;
        } else {
            idx.count = pos.count;
        }
        if (idx.count % 3 != 0) return false;
        const auto set = TexCoordSet(doc, prim);
        auto tex = attributes.find("TEXCOORD_" + std::to_string(set));
        if (tex == attributes.end()) tex = attributes.find("TEXCOORD_0");
        if (tex != attributes.end() &&
            (!glb::ReadAccessor(doc, binData.size(), *tex, "VEC2", 2, uv) ||
             uv.count != pos.count)) return false;

        // Bound expanded instances independently of the compressed input size.
        const size_t base = outMesh.vertices.size() / 3;
        if (pos.count > 9000000 - base || idx.count > 30000000 - outMesh.indices.size())
            return false;
        for (size_t i = 0; i < idx.count; ++i) {
            uint32_t v = indexed ? 0 : static_cast<uint32_t>(i);
            if (indexed) std::memcpy(&v, binData.data() + idx.offset + idx.stride * i, idx.component);
            if (v >= pos.count) return false;
            outMesh.indices.push_back(static_cast<uint32_t>(base + v));
        }
        for (size_t i = 0; i < pos.count; ++i) {
            std::array<float, 3> point{};
            std::memcpy(point.data(), binData.data() + pos.offset + pos.stride * i, sizeof(float) * 3);
            for (float value : transformPoint(transform, point)) {
                if (!std::isfinite(value)) return false;
                outMesh.vertices.push_back(value);
            }
            for (size_t j = 0; j < 2; ++j) {
                float value = 0;
                if (uv.count) {
                    const auto *src = binData.data() + uv.offset + uv.stride * i + j * uv.component;
                    if (uv.component == 4) std::memcpy(&value, src, sizeof(value));
                    else {
                        uint16_t n = 0;
                        std::memcpy(&n, src, uv.component);
                        value = n / (uv.component == 1 ? 255.f : 65535.f);
                    }
                }
                if (!std::isfinite(value)) return false;
                outMesh.texcoords.push_back(value);
            }
        }
        try {
            ApplyMaterial(*glbFile, glbDir, resourceRoot, loadTextures, outMesh, prim);
        } catch (const std::exception &) {
            // Optional material resources must not invalidate decoded geometry.
        }
        return true;
    };

    // glTF files use a Y-up coordinate system whereas GDTF specifies Z-up with
    // Y pointing into the screen. Apply a constant basis change so that models
    // match the GDTF orientation.
    Matrix axisConv;
    axisConv.u = {1.f, 0.f, 0.f};   // X -> X
    axisConv.v = {0.f, 0.f, 1.f};   // Y -> Z
    axisConv.w = {0.f, -1.f, 0.f};  // Z -> -Y
    axisConv.o = {0.f, 0.f, 0.f};

    std::vector<Matrix> transforms{axisConv};
    size_t remaining = 1000000;
    const auto &meshes = doc["meshes"];
    const bool ok = meshes.is_array() && glb::Traverse(doc, [&](const json &node, size_t depth) {
        transforms.resize(depth);
        const Matrix transform = MatrixUtils::Multiply(transforms.back(), nodeMatrix(node));
        transforms.push_back(transform);
        if (!node.contains("mesh")) return true;
        size_t id;
        if (!glb::ReadIndex(node["mesh"], id) || id >= meshes.size() ||
            !meshes[id].contains("primitives")) return false;
        const auto &prims = meshes[id]["primitives"];
        if (!prims.is_array() || prims.empty() || prims.size() > remaining) return false;
        remaining -= prims.size();
        for (const auto &prim : prims) {
            if (prim.contains("mode") && prim["mode"] != 4) continue;
            if (!readPrimitive(prim, transform)) return false;
        }
        return true;
    });
    if (!ok || outMesh.indices.empty() || !HasValidTriangleIndices(outMesh)) {
        if (error) *error = "Invalid or unsupported GLB hierarchy, accessor or triangle data";
        return false;
    }
    ComputeNormals(outMesh);
    return true;
}

bool LoadGLB(const std::string& path, Mesh& outMesh, std::string* error, bool loadTextures,
             const std::string &resourceRoot)
{
    outMesh = Mesh{};
    try {
        Mesh mesh;
        if (!DecodeGLB(path, mesh, error, loadTextures, resourceRoot)) return false;
        outMesh = std::move(mesh);
        return true;
    } catch (const std::exception &) {
        if (error) *error = "Could not decode GLB model";
        return false;
    }
}
