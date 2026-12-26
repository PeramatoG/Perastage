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
#include "fixture_dmx_addresses.h"
#include <string>
#include "types.h"
#include "mvr_matrix_source.h"
#include "geometry_bounds.h"
#include "pipe_parameters.h"
#include <memory>
#include <optional>
#include <array>

// Represents a truss object parsed from MVR
struct Truss {
    enum class DimensionSource {
        Unknown = 0,
        GdtfModel,
        GeometryDerived,
        PerastageMetadata,
        LegacySyntheticFallback,
        ManualOverride
    };

    enum class GeometryRepresentation {
        Unknown = 0,
        SymbolSymdef,
        Geometry3D,
        PublicGdtf,
        NativePerastage
    };

    std::string uuid;
    std::string classing; // Scene-wide MVR Class UUID, independent of layer ownership.
    std::string name;
    std::string gdtfSpec;
    std::string gdtfMode;
    std::string symbolFile; // 3D geometry file referenced by the Symbol
    std::string modelFile;  // Original model archive (.gtruss) if available
    std::string function;
    std::string layer; // Derived presentation/legacy compatibility label.
    std::string layerUuid; // Authoritative persistent Layer ownership.

    // Metadata fields
    std::string manufacturer;
    std::string model;
    float lengthMm = 0.0f;
    float widthMm = 0.0f;
    float heightMm = 0.0f;
    // Measured render-geometry bounds remain separate from standardized metadata.
    std::optional<GeometryBounds> localGeometryBounds;
    DimensionSource dimensionSource = DimensionSource::Unknown;
    float weightKg = 0.0f;
    std::string gdtfDescription;
    std::string crossSectionType = "TrussFramework";
    std::string crossSection;
    std::optional<float> tubeDiameterMm, tubeWallMm;
    std::optional<PipeParameters> nativePipe;
    std::shared_ptr<void> generatedResourceLease;

    // Load state is instance metadata and is never part of the truss GDTF.
    float calculatedLoadKg = 0.0f;
    float manualLoadKg = 0.0f;
    bool hasManualLoadOverride = false;

    // Optional hang position reference
    std::string position;      // Position UUID or raw vector
    std::string positionName;  // Resolved name from AUXData

    std::optional<MvrIdentifierSource> identifierSource;
    std::string fixtureIdText;
    int fixtureIdNumeric = 0;
    int unitNumber = 0;
    int customId = 0;
    int customIdType = 0;

    Matrix transform;
    Matrix localTransform;
    std::optional<MvrMatrixSource> matrixSource;
    Matrix sourceSymbolMatrix;
    Matrix sourceGeometryMatrix;
    bool hasLocalTransform = false;

    GeometryRepresentation sourceRepresentation = GeometryRepresentation::Unknown;
    std::string sourceSymbolUuid;
    std::string sourceSymdefUuid;
    std::string sourceGeometryType;
    std::string parentGroupUuid;
    std::string perastageTypeKey;
    std::string perastageAuxGdtfArchivePath;
    std::optional<FixtureDmxAddresses> dmxAddresses; // Standard ordered Address/Network owner.
    struct GdtfSourceMetadata {
        std::string manufacturer, model, description, crossSectionType, crossSection;
        std::array<float, 4> physical;
        bool operator==(const GdtfSourceMetadata &) const = default;
    };
    GdtfSourceMetadata CaptureGdtfSourceMetadata() const {
        return {manufacturer, model, gdtfDescription, crossSectionType, crossSection,
                {lengthMm, widthMm, heightMm, weightKg}};
    }
    // Read-only import evidence; never serialized as a proprietary ownership field.
    std::optional<GdtfSourceMetadata> boundGdtfMetadata;
};
