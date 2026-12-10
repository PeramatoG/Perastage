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

#include "mvr_identifier_source.h"
#include "mvr_video_device.h"
#include <optional>
#include "types.h"
#include "mvr_matrix_source.h"
#include <string>
#include <utility>
#include <vector>

struct GeometryInstance {
    // Creates an empty geometry instance.
    GeometryInstance() = default;

    // Creates a geometry instance with a model reference and local transform.
    GeometryInstance(std::string model, Matrix transform)
        : modelFile(std::move(model)), localTransform(transform) {}

    std::string modelFile;
    std::string instanceKey;
    std::string sourceSymbolUuid;
    std::string sourceSymdefUuid;
    Matrix localTransform = Matrix{};
};

enum class SceneObjectKind { SceneObject, FocusPoint, VideoScreen, Projector };

inline constexpr bool IsVideoDevice(SceneObjectKind kind) {
    return kind == SceneObjectKind::VideoScreen || kind == SceneObjectKind::Projector;
}

inline constexpr const char *MvrSceneObjectType(SceneObjectKind kind) {
    switch (kind) {
    case SceneObjectKind::SceneObject: return "SceneObject";
    case SceneObjectKind::FocusPoint: return "FocusPoint";
    case SceneObjectKind::VideoScreen: return "VideoScreen";
    case SceneObjectKind::Projector: return "Projector";
    }
    return "SceneObject";
}

// Shares geometric ownership and mutation services without losing MVR node type.
struct SceneObject {
    SceneObjectKind kind = SceneObjectKind::SceneObject;
    std::string uuid;
    std::string classing; // Scene-wide MVR Class UUID, independent of layer ownership.
    std::string name;
    std::string layer; // Derived presentation/legacy compatibility label.
    std::string layerUuid; // Authoritative persistent Layer ownership.
    std::string modelFile; // Referenced 3D model file (Geometry3D or Symdef)
    std::vector<GeometryInstance> geometries;
    Matrix transform;
    Matrix localTransform;
    std::optional<MvrMatrixSource> matrixSource;
    bool hasLocalTransform = false;
    std::string parentGroupUuid;
    std::optional<MvrIdentifierSource> identifierSource;
    std::string fixtureIdText;
    int fixtureIdNumeric = 0;
    int unitNumber = 0;
    std::optional<MvrVideoDevice> video;

    // Returns the first available model reference for this scene object.
    std::string GetPrimaryModel() const {
        if (!geometries.empty())
            return geometries.front().modelFile;
        return modelFile;
    }
};
