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
#include <string>
#include "mesh.h"
#include "mesh_geometry_conventions.h"

// Loads 3DS geometry with optional object transforms and texture decoding.
// Success replaces outMesh; failure leaves it unchanged and reports an error.
// Callers own any existing GPU resources and must release them before replacement.
bool Load3DS(const std::string& path, Mesh& outMesh,
             bool applyObjectLocalTransform = viewer3d::kApplyThreeDsObjectTransforms,
             std::string* error = nullptr, bool loadTextures = true, const std::string &resourceRoot = {});
