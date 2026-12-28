// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include "json.hpp"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

namespace glb {
using Json = nlohmann::json;

template<class T> bool ReadIndex(const Json &value, T &out) {
    if (!value.is_number_integer() ||
        (!value.is_number_unsigned() && value.get<int64_t>() < 0))
        return false;
    const auto number = value.get<uint64_t>();
    if (number > static_cast<uint64_t>(std::numeric_limits<T>::max()))
        return false;
    out = static_cast<T>(number);
    return true;
}

inline bool View(const Json &doc, size_t available, const Json &index,
                 size_t &offset, size_t &length, size_t &stride) {
    size_t i, buffer, declared;
    if (!ReadIndex(index, i) || !doc.contains("bufferViews") ||
        !doc["bufferViews"].is_array() || i >= doc["bufferViews"].size() ||
        !doc.contains("buffers") || !doc["buffers"].is_array() || doc["buffers"].empty())
        return false;
    const auto &view = doc["bufferViews"][i];
    const auto &bin = doc["buffers"][0];
    offset = stride = 0;
    // Only buffer zero without a URI refers to the GLB BIN chunk.
    return view.contains("buffer") && ReadIndex(view["buffer"], buffer) && buffer == 0 &&
           !bin.contains("uri") && bin.contains("byteLength") &&
           ReadIndex(bin["byteLength"], declared) && declared <= available &&
           (!view.contains("byteOffset") || ReadIndex(view["byteOffset"], offset)) &&
           offset <= declared && view.contains("byteLength") &&
           ReadIndex(view["byteLength"], length) && length && length <= declared - offset &&
           (!view.contains("byteStride") ||
            (ReadIndex(view["byteStride"], stride) && stride >= 4 &&
             stride <= 252 && stride % 4 == 0));
}

struct Accessor {
    size_t offset{}, stride{}, count{}, component{};
};

inline bool ReadAccessor(const Json &doc, size_t available, const Json &index,
                         const char *type, size_t components, Accessor &result) {
    size_t i, length, local = 0;
    int format;
    if (!ReadIndex(index, i) || !doc.contains("accessors") ||
        !doc["accessors"].is_array() || i >= doc["accessors"].size())
        return false;
    const auto &a = doc["accessors"][i];
    if (a.contains("sparse") || !a.contains("type") || a["type"] != type ||
        !a.contains("componentType") || !ReadIndex(a["componentType"], format) ||
        !a.contains("count") || !ReadIndex(a["count"], result.count) || !result.count ||
        (a.contains("byteOffset") && !ReadIndex(a["byteOffset"], local)) ||
        !a.contains("bufferView") || !View(doc, available, a["bufferView"], result.offset,
                                           length, result.stride))
        return false;
    const bool indices = components == 1;
    const bool normalized = a.contains("normalized") && a["normalized"] == true;
    if (indices && (result.stride || normalized ||
                    (format != 5121 && format != 5123 && format != 5125)))
        return false;
    if (!indices && !(format == 5126 && !normalized) &&
        !(components == 2 && normalized && (format == 5121 || format == 5123)))
        return false;
    result.component = format == 5121 ? 1 : format == 5123 ? 2 : 4;
    const auto element = components * result.component;
    if (!result.stride) result.stride = element;
    // The final element needs no trailing stride padding.
    if (local > length || element > length - local || result.stride < element ||
        result.count - 1 > (length - local - element) / result.stride)
        return false;
    result.offset += local;
    return result.offset % result.component == 0 && local % result.component == 0;
}

// Validate before expanding meshes. Each instance has its own transform, so
// track the current path instead of globally suppressing repeated references.
template<class Visit>
bool Traverse(const Json &doc, Visit visit) {
    if (!doc.contains("nodes") || !doc["nodes"].is_array()) return false;
    const auto &nodes = doc["nodes"];
    constexpr size_t maxVisits = 1000000, maxDepth = 256;
    if (nodes.empty() || nodes.size() > maxVisits) return false;
    std::vector<bool> active(nodes.size()), child(nodes.size()), visited(nodes.size());
    const auto budget = std::min(maxVisits, nodes.size() * 8 + 4096);
    size_t visits = 0;
    struct Frame { size_t id, next; };
    std::vector<Frame> path;
    auto walk = [&](size_t root) {
        path.push_back({root, 0});
        while (!path.empty()) {
            auto &[id, next] = path.back();
            if (id >= nodes.size()) return false;
            const auto &node = nodes[id];
            if (!next) {
                if (active[id] || ++visits > budget || path.size() > maxDepth ||
                    !node.is_object() || !visit(node, path.size())) return false;
                active[id] = visited[id] = true;
            }
            if (node.contains("children")) {
                const auto &children = node["children"];
                if (!children.is_array()) return false;
                if (next < children.size()) {
                    size_t index;
                    if (!ReadIndex(children[next++], index)) return false;
                    path.push_back({index, 0});
                    continue;
                }
            }
            active[id] = false;
            path.pop_back();
        }
        return true;
    };
    if (doc.contains("scenes")) {
        size_t selected = 0;
        const auto &scenes = doc["scenes"];
        if ((doc.contains("scene") && !ReadIndex(doc["scene"], selected)) ||
            !scenes.is_array() || selected >= scenes.size() ||
            !scenes[selected].contains("nodes") || !scenes[selected]["nodes"].is_array())
            return false;
        for (const auto &root : scenes[selected]["nodes"]) {
            size_t id;
            if (!ReadIndex(root, id) || !walk(id)) return false;
        }
    } else {
        if (doc.contains("scene")) return false;
        for (const auto &node : nodes) {
            if (!node.contains("children")) continue;
            if (!node["children"].is_array()) return false;
            for (const auto &entry : node["children"]) {
                size_t id;
                if (!ReadIndex(entry, id) || id >= nodes.size()) return false;
                child[id] = true;
            }
        }
        for (size_t i = 0; i < nodes.size(); ++i)
            if (!child[i] && !walk(i)) return false;
        for (bool reached : visited) if (!reached) return false;
    }
    return visits != 0;
}
} // namespace glb
