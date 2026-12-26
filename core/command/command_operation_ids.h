#pragma once

namespace perastage::command::transform {

inline constexpr char kPositionCommandId[] = "scene.transform.position";
inline constexpr char kRotationCommandId[] = "scene.transform.rotation";
inline constexpr char kBatchCommandId[] = "scene.transform.batch";

} // namespace perastage::command::transform

namespace perastage::command::selection {

inline constexpr const char *kUpdateCommandId = "scene.selection.update";
inline constexpr const char *kClearCommandId = "scene.selection.clear";

} // namespace perastage::command::selection

namespace perastage::command::scene_tools {

inline constexpr const char *kGroupCreateCommandId = "scene.group.create";
inline constexpr const char *kGroupUngroupCommandId = "scene.group.ungroup";
inline constexpr const char *kFixtureToSupportCommandId =
    "scene.convert.fixture_to_support";
inline constexpr const char *kSceneObjectsToTrussesCommandId =
    "scene.convert.scene_objects_to_trusses";

} // namespace perastage::command::scene_tools

namespace perastage::command::dmx {
inline constexpr char kValidate[] = "scene.patch.validate";
inline constexpr char kModes[] = "scene.fixture.modes";
inline constexpr char kPreview[] = "scene.autopatch.preview";
inline constexpr char kApply[] = "scene.autopatch.apply";
inline constexpr char kUpdate[] = "scene.patch.update";
inline constexpr char kMode[] = "scene.fixture.mode";
} // namespace perastage::command::dmx
