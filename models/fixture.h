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
#include "types.h"
#include "gdtf_package.h"
#include "mvr_matrix_source.h"
#include <string>
#include <optional>

// Tracks where editable fixture physical properties came from.
enum class FixturePhysicalPropertiesSource {
    Unknown,
    Gdtf,
    LegacyMvrFixtureNode,
    Manual
};

// Distinguishes absent project color metadata from a stored value or clear.
enum class FixtureProjectColorState { Missing, Present, ExplicitEmpty };

// Represents a lighting fixture object parsed from MVR
struct Fixture {
    std::string uuid;             // Unique identifier from the MVR file
    std::string classing; // Scene-wide MVR Class UUID, independent of layer ownership.
    std::string instanceName;     // Name of this fixture instance (from MVR)
    std::string typeName;         // GDTF fixture type name
  std::string
      requestedFixtureName; // Original MVR fixture name used for matching
    std::string gdtfSpec;         // GDTF file name
    gdtf_package::Provenance package;
    std::string ModelFileName() const {
      if (package.Matches(gdtfSpec))
        return package.filename;
      const auto name = gdtf_package::Leaf(gdtfSpec);
      return gdtf_package::InternalName(name) && !typeName.empty() ? typeName + ".gdtf" : name;
    }
    // Explicit PSTG-only definition binding; never serialized into scene.mvr.
    std::string projectSymbolDefinitionId;
  // Session-only evidence. Never serialize this into project or MVR metadata.
  std::string confirmedProfileHash, confirmedProfileMode, confirmedProfileType;
  std::string originalMvrGdtfSpec; // Original MVR GDTF archive reference
                                   // preserved for safe restore/export
    std::string gdtfMode;         // GDTF mode name (optional)
    std::string focus;            // Focus reference UUID (optional)
    std::string function;         // Function string (optional)
    std::string layer; // Derived presentation/legacy compatibility label.
    std::string layerUuid; // Authoritative persistent Layer ownership.

    std::string position;         // Position reference UUID or raw vector (if applicable)
    std::string positionName;     // Resolved position name if available
    std::string address;          // DMX address in string format (e.g., "1.1")
    std::optional<FixtureDmxAddresses> dmxAddresses; // Standard ordered assignments; address projects break 0.
    std::string matrixRaw;        // Raw matrix string from XML (to be parsed later)
    Matrix transform;             // Parsed transformation matrix
    Matrix localTransform;         // Local transform relative to parent GroupObject
    std::optional<MvrMatrixSource> matrixSource;
  bool hasLocalTransform =
      false; // True when localTransform was explicitly assigned
    std::string parentGroupUuid;    // Parent GroupObject UUID when grouped

    // Perastage-only visual color used in plans, summaries, legends, and viewers.
    std::string visualColorHex;
    // Tracks durable project-instance color ownership.
    FixtureProjectColorState visualColorState = FixtureProjectColorState::Missing;
    // Automatic fixture-type color is separate from project metadata.
    std::string automaticVisualColorHex;
    // Official MVR Fixture/Color represented as UI hex and converted to/from CIE xyY.
    std::string mvrFixtureColorHex;
    std::string mvrFixtureColorCie;
    std::string mvrFixtureColorAtImport;

    std::optional<MvrIdentifierSource> identifierSource;
    std::string fixtureIdText;    // Canonical MVR FixtureID, independent of numeric ID.
    int fixtureId = 0;            // Application selection alias; explicit edits renumber.
    int fixtureIdNumeric = 0;     // Canonical numeric ID, including zero and duplicates.
    int unitNumber = 0;           // Unit number (if available)
    int customId = 0;             // Custom ID field
    int customIdType = 0;         // Custom ID type code

    bool dmxInvertPan = false;    // Pan inversion flag
    bool dmxInvertTilt = false;   // Tilt inversion flag

    float powerConsumptionW = 0.0f; // Power consumption in watts
    bool powerConsumptionWPresent = false;
    std::optional<float> sourcePowerConsumptionW;
    std::optional<float> planningPowerOverrideW;
    bool HasPlanningPower() const {
      return planningPowerOverrideW.has_value() || powerConsumptionWPresent || powerConsumptionW != 0.0f;
    }
    void SetSourcePlanningPower(std::optional<float> value) {
      sourcePowerConsumptionW = value;
      powerConsumptionWPresent = planningPowerOverrideW.has_value() || value.has_value();
      powerConsumptionW = planningPowerOverrideW.value_or(value.value_or(0.0f));
    }
    void SetPlanningPowerOverride(float value) {
      planningPowerOverrideW = value;
      powerConsumptionW = value;
      powerConsumptionWPresent = true;
      physicalPropertiesSource = FixturePhysicalPropertiesSource::Manual;
      physicalPropertiesDirty = true;
    }
    float weightKg = 0.0f;          // Fixture weight in kilograms
    FixturePhysicalPropertiesSource physicalPropertiesSource =
      FixturePhysicalPropertiesSource::Unknown; // Source for editable physical
                                                // values
  bool physicalPropertiesDirty =
      false; // True when the user edited physical values

    std::string category;         // Fixture category (Spot, Wash, etc.)
    std::string categorySource;   // Category source (Manual, AutoFallback, ...)
    std::string categorySourceReason; // Why category fallback was applied

    // Returns the fixture translation as an array.
    std::array<float,3> GetPosition() const { return transform.o; }
};
