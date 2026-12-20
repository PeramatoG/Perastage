#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if rg -n 'ConfigManager|wx/|wx[A-Z]|gui/|mvrimporter|mvrexporter|filesystem' \
    core/patch/interactive_patch.{h,cpp} core/patch/patch_order.h \
    core/fixture_patch_service.h core/fixture_network_service.h models/fixture_dmx_addresses.h models/fixture_network_assignment.h core/fixture_support_conversion.h core/fixture_identifier_values.h core/truss_gdtf_binding.h; then
  echo "Fixture DMX patch policy must remain GUI-independent and free of I/O." >&2
  exit 1
fi
rg -q 'SetFixturePrimaryPatch' core/autopatcher.cpp
rg -q 'SetFixturePrimaryPatch' gui/fixturetable/fixture_table_edit_service.cpp
rg -q 'ResolveFixturePatch' mvr/mvr_export_preparation.cpp
rg -q 'ReadFixtureAddresses' mvr/mvr_scene_node_reader.cpp
rg -q 'CheckFixtureAddressProjection' mvr/mvrexporter.cpp
rg -q 'ScanFixtureAddresses' mvr/mvr_standard_preservation.cpp
if rg -n 'ConfigManager|wx/|wx[A-Z]|gui/' core/fixture_network_reference.{h,cpp}; then
  echo "Fixture Network reference evidence must remain GUI-independent." >&2
  exit 1
fi
rg -q 'CheckReferences' mvr/mvr_standard_preservation.cpp
rg -q 'inspectNetworks' core/gdtf/editor/project_fixture_gdtf_apply_adapter.cpp
rg -q 'ReadSupportAddresses' mvr/mvr_scene_node_reader.cpp
rg -q 'InspectFixtureToSupport' core/command/command_scene_tools.cpp
rg -q 'ConversionAddresses' core/scene_node_operations.cpp
rg -q 'ReadTrussAddresses' mvr/mvr_scene_node_reader.cpp
rg -q 'CheckTrussAddressBindings' mvr/mvr_standard_preservation.cpp
rg -q 'CheckSerializedTrussAddressBindings' mvr/mvrexporter.cpp
rg -q 'PrepareFixturePrimaryPatch' core/patch/interactive_patch.cpp
rg -U -q 'addToolWithDisabledIcon\(layoutViewsToolBar, ID_View_InteractivePatch,[^;]*wxITEM_CHECK' gui/mainwindow_menu.cpp
rg -q 'if .*enable && .*ui_dmx_patch_visible' gui/mainwindow_dmx_patch.cpp
rg -q '!active.*SetInteractive\(false\)' gui/mainwindow_dmx_patch.cpp
if sed -n '/^void DmxPatchPanel::Motion(/,/^}/p' gui/patch/dmx_patch_drag.cpp |
    rg 'ReadGdtf|ReadWireNames|RefreshSnapshot|PushUndo|Commit\('; then
  echo "Patch motion must use cached definitions and leave history untouched." >&2
  exit 1
fi
echo "Fixture patch preservation boundary check passed."
