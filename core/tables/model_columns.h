// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once

// Storage bindings. Persistent preferences use semantic column IDs.
namespace FixtureTableColumns {

enum class Column : int {
  FixtureId = 0,
  Name,
  Type,
  Layer,
  HangPosition,
  Universe,
  Channel,
  Mode,
  ChannelCount,
  ModelFile,
  PositionX,
  PositionY,
  PositionZ,
  Roll,
  Pitch,
  Yaw,
  Power,
  Weight,
  Category,
  VisualColor,
  MvrColor,
  Class,
  Group,
  FocusPoint,
  Function,
  FixtureIdText,
  FixtureIdNumeric,
  Count
};
} // namespace FixtureTableColumns

namespace TrussTableColumns {
enum class Column : int {
  Name = 0,
  Layer,
  ModelFile,
  HangPosition,
  PositionX,
  PositionY,
  PositionZ,
  Roll,
  Pitch,
  Yaw,
  Manufacturer,
  Model,
  Length,
  Width,
  Height,
  Weight,
  Load,
  Class,
  Group,
  Function,
  Count
};
} // namespace TrussTableColumns

namespace SupportTableColumns {
enum class Column : int {
  SupportId = 0,
  Name,
  Type,
  Function,
  Motor,
  DummyPreset,
  Layer,
  HangPosition,
  PositionX,
  PositionY,
  PositionZ,
  Roll,
  Pitch,
  Yaw,
  ChainLength,
  Capacity,
  Weight,
  Load,
  Class,
  Group,
  Count
};
} // namespace SupportTableColumns

namespace SceneObjectTableColumns {
enum class Column : int {
  Name = 0,
  Layer,
  ModelFile,
  PositionX,
  PositionY,
  PositionZ,
  Roll,
  Pitch,
  Yaw,
  Class,
  Group,
  Count
};
} // namespace SceneObjectTableColumns

namespace LayerTableColumns {
enum class Column : int { Visible = 0, Layer, Color, Editable, Active, Count };
} // namespace LayerTableColumns

namespace OrganizationTableColumns {
enum class Column : int { Name = 0, Members, Uuid, Visible, Editable, Count };
}
