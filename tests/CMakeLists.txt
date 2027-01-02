set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(wxWidgets REQUIRED COMPONENTS core base aui gl html stc)
include(${wxWidgets_USE_FILE})
find_package(tinyxml2 CONFIG REQUIRED)
find_package(CURL REQUIRED)
find_package(Python3 COMPONENTS Interpreter REQUIRED)

enable_testing()

add_executable(scene_file_drop_plan_test scene_file_drop_plan_test.cpp)
target_include_directories(scene_file_drop_plan_test PRIVATE ../gui)
add_test(NAME SceneFileDropPlan COMMAND scene_file_drop_plan_test)
set_tests_properties(SceneFileDropPlan PROPERTIES LABELS "standard-strict;unit;gui")

add_executable(fixture_pose_test fixture_pose_test.cpp)
target_link_libraries(fixture_pose_test PRIVATE perastage_fixture_pose)
add_test(NAME FixtureFocusPose COMMAND fixture_pose_test)
set_tests_properties(FixtureFocusPose PROPERTIES LABELS "standard-strict;unit;geometry;gdtf")

add_executable(perastage_cli_runner_test perastage_cli_runner_test.cpp)
target_link_libraries(perastage_cli_runner_test PRIVATE perastage_cli_support)
target_include_directories(perastage_cli_runner_test PRIVATE ../third_party)
target_compile_definitions(perastage_cli_runner_test PRIVATE
                           PERASTAGE_CLI_TEST_VERSION="${PROJECT_VERSION}")
add_test(NAME PerastageCliRunner COMMAND perastage_cli_runner_test)
set_tests_properties(PerastageCliRunner PROPERTIES
                     LABELS "standard-strict;architecture;cli")

add_executable(gdtf_filename_policy_test gdtf_filename_policy_test.cpp
               support/gdtf_test_fixture_builder.cpp)
target_include_directories(gdtf_filename_policy_test PRIVATE
                           ../core support)
target_link_libraries(gdtf_filename_policy_test PRIVATE
                      perastage_gdtf_filename_policy)
add_test(NAME GdtfFilenamePolicy COMMAND gdtf_filename_policy_test)
set_tests_properties(GdtfFilenamePolicy PROPERTIES
                     LABELS "standard-strict;unit;gdtf;architecture")

add_executable(layer_validation_test layer_validation_test.cpp)
target_include_directories(layer_validation_test PRIVATE ../core ../models)
target_link_libraries(layer_validation_test PRIVATE perastage_layer_validation)
add_test(NAME LayerValidation COMMAND layer_validation_test)
set_tests_properties(LayerValidation PROPERTIES
                     LABELS "standard-strict;unit;layers;architecture")

add_executable(external_scene_command_equivalence_test
               external_scene_command_equivalence_test.cpp
               support/gdtf_test_fixture_builder.cpp)
target_include_directories(external_scene_command_equivalence_test PRIVATE
                           ../core ../models ../mvr support)
target_link_libraries(external_scene_command_equivalence_test PRIVATE
                      perastage_external_scene_workflow
                      perastage_command_text_processor
                      perastage_mvr_read)
add_test(NAME ExternalSceneCommandEquivalence
         COMMAND external_scene_command_equivalence_test)
set_tests_properties(ExternalSceneCommandEquivalence PROPERTIES
                     LABELS "standard-strict;architecture;cli;command;mvr")

add_executable(perastage_cli_inspection_presentation_test
               cli_inspection_presentation_test.cpp)
target_include_directories(perastage_cli_inspection_presentation_test PRIVATE
                           ../cli ../third_party)
target_link_libraries(perastage_cli_inspection_presentation_test PRIVATE
                      perastage_cli_support)
add_test(NAME PerastageCliInspectionPresentation
         COMMAND perastage_cli_inspection_presentation_test)
set_tests_properties(PerastageCliInspectionPresentation PROPERTIES
                     LABELS "standard-strict;architecture;cli;inspection")

add_test(NAME PerastageCliSmoke
         COMMAND "${Python3_EXECUTABLE}"
                 "${CMAKE_CURRENT_SOURCE_DIR}/perastage_cli_smoke_test.py"
                 "$<TARGET_FILE:perastage_cli>" "${PROJECT_VERSION}")
set_tests_properties(PerastageCliSmoke PROPERTIES
                     LABELS "standard-strict;architecture;cli" TIMEOUT 20)

add_test(NAME PerastageCliInspect
         COMMAND "${Python3_EXECUTABLE}"
                 "${CMAKE_CURRENT_SOURCE_DIR}/perastage_cli_inspect_test.py"
                 "$<TARGET_FILE:perastage_cli>")
set_tests_properties(PerastageCliInspect PROPERTIES
                     LABELS "standard-strict;architecture;cli;inspection"
                     TIMEOUT 30)

add_test(NAME PerastageCliScene
         COMMAND "${Python3_EXECUTABLE}"
                 "${CMAKE_CURRENT_SOURCE_DIR}/perastage_cli_scene_test.py"
                 "$<TARGET_FILE:perastage_cli>")
set_tests_properties(PerastageCliScene PROPERTIES
                     LABELS "standard-strict;architecture;cli;mvr;command"
                     TIMEOUT 30)
add_executable(viewport_mouse_navigation_test viewport_mouse_navigation_test.cpp)
target_include_directories(viewport_mouse_navigation_test PRIVATE ../viewer_common)
add_test(NAME ViewportMouseNavigation COMMAND viewport_mouse_navigation_test)

set(PERASTAGE_TEST_MVR_CATALOG_SOURCES
    ../mvr/gdtf_catalog_matcher.cpp
    ../mvr/gdtf_candidate_ranking.cpp
    ../mvr/gdtf_catalog_parser.cpp)

add_executable(fixture_line_distribution_test
               fixture_line_distribution_test.cpp
               ../core/fixture_line_distribution.cpp
               ../core/magnet_snap.cpp
               ../core/truss_attachment_paths.cpp
               ../core/truss_attachment_candidates.cpp
               ../core/truss_screen_snap.cpp
               ../core/geometry_bounds_resolver.cpp
               ../core/filesystem_path_utils.cpp
               ../core/scene_grouping.cpp ../core/scene_node_operations.cpp
               ../models/mvrscene.cpp
               ../viewer3d/loader3ds.cpp ../viewer3d/loaderglb.cpp)
target_include_directories(fixture_line_distribution_test PRIVATE
                           ../core ../models ../viewer3d ../third_party)
target_link_libraries(fixture_line_distribution_test PRIVATE
                      perastage_archive_zip_directory
                      perastage_gdtf_read
                      tinyxml2::tinyxml2 ${wxWidgets_LIBRARIES})
add_test(NAME FixtureLineDistribution COMMAND fixture_line_distribution_test)

include(${CMAKE_SOURCE_DIR}/cmake/PerastageGitBashResolver.cmake)

add_library(perastage_test_no_dialog OBJECT windows_no_dialog_runtime.cpp)
link_libraries($<TARGET_OBJECTS:perastage_test_no_dialog>)
link_libraries(perastage_project_archive_publication perastage_project_recovery)

function(set_perastage_test_labels test_name)
    set(options)
    set(oneValueArgs LAYER)
    set(multiValueArgs DOMAINS EXTRA)
    cmake_parse_arguments(TEST_LABEL "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
    set(labels)
    if(TEST_LABEL_LAYER)
        list(APPEND labels "${TEST_LABEL_LAYER}")
    endif()
    if(TEST_LABEL_DOMAINS)
        list(APPEND labels ${TEST_LABEL_DOMAINS})
    endif()
    if(TEST_LABEL_EXTRA)
        list(APPEND labels ${TEST_LABEL_EXTRA})
    endif()
    if(labels)
        set_tests_properties(${test_name} PROPERTIES LABELS "${labels}")
    endif()
endfunction()

function(add_bash_policy_test test_name script_path)
    set(options)
    set(oneValueArgs)
    set(multiValueArgs LABELS ARGS)
    cmake_parse_arguments(POLICY "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
    add_test(NAME ${test_name}
             COMMAND "${BASH_EXECUTABLE}" "${script_path}" ${POLICY_ARGS})
    set_tests_properties(${test_name} PROPERTIES
                         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
                         ENVIRONMENT "PERASTAGE_TEST_PYTHON=${Python3_EXECUTABLE};PERASTAGE_TEST_BASH=${BASH_EXECUTABLE}")
    if(POLICY_LABELS)
        list(JOIN POLICY_LABELS ";" labels)
        set_tests_properties(${test_name} PROPERTIES LABELS "${labels}")
    endif()
endfunction()

function(add_repository_policy_test test_name command_path)
    set(options)
    set(oneValueArgs)
    set(multiValueArgs LABELS ARGS)
    cmake_parse_arguments(POLICY "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
    add_test(NAME ${test_name}
             COMMAND "${command_path}" ${POLICY_ARGS})
    set_tests_properties(${test_name} PROPERTIES
                         WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
                         ENVIRONMENT "PERASTAGE_TEST_PYTHON=${Python3_EXECUTABLE};PERASTAGE_TEST_BASH=${BASH_EXECUTABLE}")
    if(POLICY_LABELS)
        list(JOIN POLICY_LABELS ";" labels)
        set_tests_properties(${test_name} PROPERTIES LABELS "${labels}")
    endif()
endfunction()

add_executable(xml_schema_validation_test xml_schema_validation_test.cpp)
target_compile_definitions(xml_schema_validation_test PRIVATE
                           PERASTAGE_TEST_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
target_link_libraries(xml_schema_validation_test PRIVATE perastage_inspection_validation)
add_test(NAME XmlSchemaValidation COMMAND xml_schema_validation_test)
set_perastage_test_labels(XmlSchemaValidation LAYER standard-strict DOMAINS architecture core security gdtf mvr)

add_executable(inspection_contract_test inspection_contract_test.cpp)
target_link_libraries(inspection_contract_test PRIVATE perastage_inspection_core)
add_test(NAME InspectionContract COMMAND inspection_contract_test)

add_executable(command_contract_test command_contract_test.cpp)
target_link_libraries(command_contract_test PRIVATE perastage_command_core)
add_test(NAME CommandContract COMMAND command_contract_test)
set_perastage_test_labels(CommandContract LAYER unit DOMAINS command architecture)

add_executable(capability_catalog_test capability_catalog_test.cpp)
target_include_directories(capability_catalog_test PRIVATE ../third_party)
target_link_libraries(capability_catalog_test PRIVATE
                      perastage_capability_serialization
                      perastage_command_transform
                      perastage_command_selection
                      perastage_command_scene_tools)
add_test(NAME CapabilityCatalog COMMAND capability_catalog_test)

add_executable(local_ipc_test local_ipc_test.cpp)
target_include_directories(local_ipc_test PRIVATE ../third_party)
target_link_libraries(local_ipc_test PRIVATE
                      perastage_cli_support
                      perastage_live_request_executor
                      perastage_mvr_scene_model)
add_test(NAME LocalIpc COMMAND local_ipc_test)
set_perastage_test_labels(LocalIpc LAYER integration DOMAINS cli architecture)

add_executable(live_scene_discovery_test live_scene_discovery_test.cpp)
target_include_directories(live_scene_discovery_test PRIVATE ../third_party)
target_link_libraries(live_scene_discovery_test PRIVATE
                      perastage_live_request_executor
                      perastage_mvr_scene_model)
add_test(NAME LiveSceneDiscovery COMMAND live_scene_discovery_test)
set_perastage_test_labels(LiveSceneDiscovery LAYER integration
                          DOMAINS cli query architecture)

add_executable(live_selection_test live_selection_test.cpp)
target_include_directories(live_selection_test PRIVATE ../third_party)
target_link_libraries(live_selection_test PRIVATE
                      perastage_live_request_executor
                      perastage_mvr_scene_model)
add_test(NAME LiveSelection COMMAND live_selection_test)
set_perastage_test_labels(LiveSelection LAYER integration
                          DOMAINS cli command query architecture)

add_executable(live_catalog_test live_catalog_test.cpp)
target_include_directories(live_catalog_test PRIVATE ../third_party)
target_link_libraries(live_catalog_test PRIVATE perastage_live_catalog)
add_test(NAME LiveCatalog COMMAND live_catalog_test)
set_tests_properties(LiveCatalog PROPERTIES TIMEOUT 20)
set_perastage_test_labels(LiveCatalog LAYER integration DOMAINS cli query gdtf)

add_executable(live_dmx_test live_dmx_test.cpp ../core/runtime_storage.cpp ../core/logger.cpp)
target_include_directories(live_dmx_test PRIVATE ../third_party)
target_link_libraries(live_dmx_test PRIVATE perastage_live_request_executor perastage_mvr_scene_model)
add_test(NAME LiveDmx COMMAND live_dmx_test)
set_perastage_test_labels(LiveDmx LAYER integration DOMAINS cli command query architecture)

add_executable(live_transform_batch_test live_transform_batch_test.cpp)
target_include_directories(live_transform_batch_test PRIVATE ../third_party)
target_link_libraries(live_transform_batch_test PRIVATE
                      perastage_live_request_executor
                      perastage_mvr_scene_model)
add_test(NAME LiveTransformBatch COMMAND live_transform_batch_test)
set_perastage_test_labels(LiveTransformBatch LAYER integration
                          DOMAINS cli command architecture)

add_executable(live_cli_request_test live_cli_request_test.cpp)
target_include_directories(live_cli_request_test PRIVATE ../third_party)
target_link_libraries(live_cli_request_test PRIVATE perastage_cli_support)
add_test(NAME LiveCliRequest COMMAND live_cli_request_test)
set_perastage_test_labels(LiveCliRequest LAYER integration
                          DOMAINS cli architecture)

add_repository_policy_test(LiveSelectionPublication ${Python3_EXECUTABLE}
                          LABELS standard-strict architecture cli gui command
                          ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_live_selection_publication.py)

add_executable(osc_adapter_test osc_adapter_test.cpp)
target_link_libraries(osc_adapter_test PRIVATE
                      perastage_osc_command_adapter
                      perastage_mvr_scene_model)
add_test(NAME OscAdapter COMMAND osc_adapter_test)
set_perastage_test_labels(OscAdapter LAYER integration
                          DOMAINS command architecture)
set_perastage_test_labels(CapabilityCatalog LAYER unit
                          DOMAINS capability command query architecture)

add_executable(capability_core_link_test capability_core_link_test.cpp)
target_link_libraries(capability_core_link_test PRIVATE perastage_capability_core)
add_test(NAME CapabilityCoreLink COMMAND capability_core_link_test)
set_perastage_test_labels(CapabilityCoreLink LAYER unit
                          DOMAINS capability architecture)

add_executable(scene_query_test scene_query_test.cpp)
target_link_libraries(scene_query_test PRIVATE perastage_query_core
                      perastage_mvr_scene_model)
add_test(NAME SceneQuery COMMAND scene_query_test)
set_perastage_test_labels(SceneQuery LAYER unit DOMAINS query architecture)

add_executable(fixture_patch_address_test fixture_patch_address_test.cpp)
target_include_directories(fixture_patch_address_test PRIVATE ../core)
add_test(NAME FixturePatchAddress COMMAND fixture_patch_address_test)
set_perastage_test_labels(FixturePatchAddress LAYER unit
                          DOMAINS query core mvr)

add_executable(command_mutation_transaction_test
               command_mutation_transaction_test.cpp)
target_link_libraries(command_mutation_transaction_test
                      PRIVATE perastage_command_core)
add_test(NAME CommandMutationTransaction COMMAND command_mutation_transaction_test)
set_perastage_test_labels(CommandMutationTransaction LAYER unit
                          DOMAINS command architecture)

add_executable(command_transform_test command_transform_test.cpp)
target_link_libraries(command_transform_test PRIVATE
                      perastage_command_transform_text_adapter
                      perastage_command_transform
                      perastage_mvr_scene_model)
add_test(NAME CommandTransform COMMAND command_transform_test)
set_perastage_test_labels(CommandTransform LAYER unit
                          DOMAINS command architecture)

if(BASH_EXECUTABLE)
  add_bash_policy_test(PositionToolBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_position_tool_boundary.sh
                       LABELS architecture gui viewer2d)
endif()

add_executable(position_selection_test position_selection_test.cpp
               ../viewer2d/position_insertion_overlay.cpp
               ../viewer2d/viewer2d_coordinate_math.cpp)
target_include_directories(position_selection_test PRIVATE ../viewer2d)
target_link_libraries(position_selection_test PRIVATE
                      perastage_command_transform perastage_mvr_scene_model)
add_test(NAME PositionSelection COMMAND position_selection_test)
set_perastage_test_labels(PositionSelection LAYER unit DOMAINS command viewer2d)

add_executable(command_transform_batch_test command_transform_batch_test.cpp)
target_link_libraries(command_transform_batch_test PRIVATE
                      perastage_command_transform
                      perastage_mvr_scene_model)
add_test(NAME CommandTransformBatch COMMAND command_transform_batch_test)
set_perastage_test_labels(CommandTransformBatch LAYER unit
                          DOMAINS command architecture)

add_executable(command_selection_test command_selection_test.cpp)
target_link_libraries(command_selection_test PRIVATE
                      perastage_command_selection_text_adapter
                      perastage_command_transform_text_adapter
                      perastage_mvr_scene_model)
add_test(NAME CommandSelection COMMAND command_selection_test)
set_perastage_test_labels(CommandSelection LAYER unit
                          DOMAINS command architecture)

add_executable(command_text_processor_test command_text_processor_test.cpp)
target_link_libraries(command_text_processor_test PRIVATE
                      perastage_command_text_processor
                      perastage_mvr_scene_model)
add_test(NAME CommandTextProcessor COMMAND command_text_processor_test)
set_perastage_test_labels(CommandTextProcessor LAYER unit
                          DOMAINS command architecture)

add_executable(command_scene_tools_test command_scene_tools_test.cpp)
target_link_libraries(command_scene_tools_test PRIVATE
                      perastage_command_scene_tools
                      perastage_mvr_scene_model)
add_test(NAME CommandSceneTools COMMAND command_scene_tools_test)
set_perastage_test_labels(CommandSceneTools LAYER unit
                          DOMAINS command architecture)

add_executable(command_json_serializer_test command_json_serializer_test.cpp)
target_include_directories(command_json_serializer_test PRIVATE ../third_party)
target_link_libraries(command_json_serializer_test
                      PRIVATE perastage_command_serialization)
add_test(NAME CommandJsonSerializer COMMAND command_json_serializer_test)
set_perastage_test_labels(CommandJsonSerializer LAYER unit
                          DOMAINS command serialization)
set_perastage_test_labels(InspectionContract
                          LAYER perastage-extension
                          DOMAINS architecture core)

add_executable(inspection_json_serializer_test
               inspection_json_serializer_test.cpp)
target_include_directories(inspection_json_serializer_test PRIVATE
                           ../third_party)
target_link_libraries(inspection_json_serializer_test PRIVATE
                      perastage_inspection_serialization)
add_test(NAME InspectionJsonSerializer COMMAND inspection_json_serializer_test)
set_perastage_test_labels(InspectionJsonSerializer
                          LAYER perastage-extension
                          DOMAINS architecture core)

add_executable(inspection_report_json_serializer_test
               inspection_report_json_serializer_test.cpp)
target_include_directories(inspection_report_json_serializer_test PRIVATE
                           ../third_party)
target_link_libraries(inspection_report_json_serializer_test PRIVATE
                      perastage_inspection_report_serialization)
add_test(NAME InspectionReportJsonSerializer
         COMMAND inspection_report_json_serializer_test)
set_perastage_test_labels(InspectionReportJsonSerializer
                          LAYER perastage-extension
                          DOMAINS architecture core inspection gdtf mvr)

add_executable(package_inspection_test package_inspection_test.cpp)
target_link_libraries(package_inspection_test PRIVATE
                      perastage_inspection_package)
add_test(NAME PackageInspection COMMAND package_inspection_test)
set_perastage_test_labels(PackageInspection
                          LAYER standard-strict
                          DOMAINS architecture core zip gdtf mvr security)

add_executable(resource_inspection_test resource_inspection_test.cpp
               ../gui/inspection/inspector_preview_policy.cpp)
target_include_directories(resource_inspection_test PRIVATE ../core ../gui)
target_link_libraries(resource_inspection_test PRIVATE
                      perastage_inspection_nested_gdtf ${wxWidgets_LIBRARIES})
add_test(NAME ResourceInspection COMMAND resource_inspection_test)
set_perastage_test_labels(ResourceInspection
                          LAYER standard-strict
                          DOMAINS architecture core zip gdtf mvr security)

add_executable(inspector_presentation_test
               inspector_presentation_test.cpp
               ../gui/inspection/inspector_presentation.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(inspector_presentation_test PRIVATE ../gui ../core)
add_test(NAME InspectorPresentation COMMAND inspector_presentation_test)
set_perastage_test_labels(InspectorPresentation
                          LAYER standard-strict
                          DOMAINS architecture gui inspection gdtf mvr)

add_executable(gdtf_inspector_presentation_test
               gdtf_inspector_presentation_test.cpp
               ../gui/inspection/gdtf_inspector_presentation.cpp
               ../gui/gdtf/gdtf_mode_browser_presenter.cpp)
target_include_directories(gdtf_inspector_presentation_test
                           PRIVATE ../core ../gui)
add_test(NAME GdtfInspectorPresentation
         COMMAND gdtf_inspector_presentation_test)
set_perastage_test_labels(GdtfInspectorPresentation
                          LAYER standard-strict
                          DOMAINS architecture gui inspection gdtf)

add_executable(inspector_models_test
               inspector_models_test.cpp
               ../gui/inspector_models.cpp)
target_include_directories(inspector_models_test PRIVATE ../core ../gui)
target_link_libraries(inspector_models_test PRIVATE perastage_inspection_mvr
                                                    perastage_inspection_resource)
add_test(NAME InspectorModels COMMAND inspector_models_test)
set_perastage_test_labels(InspectorModels
                          LAYER standard-strict
                          DOMAINS architecture gui inspection mvr)

add_executable(inspector_async_worker_test
               inspector_async_worker_test.cpp
               ../gui/inspection/inspector_async_worker.cpp)
target_include_directories(inspector_async_worker_test PRIVATE ../gui)
add_test(NAME InspectorAsyncWorker COMMAND inspector_async_worker_test)
set_perastage_test_labels(InspectorAsyncWorker
                          LAYER standard-strict
                          DOMAINS architecture gui inspection threading)

add_executable(inspector_async_worker_legacy_test
               inspector_async_worker_test.cpp
               ../gui/inspection/inspector_async_worker.cpp)
target_include_directories(inspector_async_worker_legacy_test PRIVATE ../gui)
target_compile_definitions(inspector_async_worker_legacy_test
                           PRIVATE PERASTAGE_MACOS15_LEGACY_THREAD_COMPAT=1)
add_test(NAME InspectorAsyncWorkerLegacy
         COMMAND inspector_async_worker_legacy_test)
set_perastage_test_labels(InspectorAsyncWorkerLegacy
                          LAYER standard-strict
                          DOMAINS architecture gui inspection threading)

add_executable(inspector_preview_policy_test
               inspector_preview_policy_test.cpp
               ../gui/inspection/inspector_preview_policy.cpp)
target_include_directories(inspector_preview_policy_test PRIVATE ../core ../gui)
add_test(NAME InspectorPreviewPolicy COMMAND inspector_preview_policy_test)
set_perastage_test_labels(InspectorPreviewPolicy
                          LAYER standard-strict
                          DOMAINS architecture gui inspection security)

add_executable(inspector_resource_presentation_test
               inspector_resource_presentation_test.cpp
               ../gui/inspection/inspector_resource_presentation.cpp
               ../gui/inspection/inspector_primary_xml_policy.cpp)
target_include_directories(inspector_resource_presentation_test PRIVATE ../core ../gui)
add_test(NAME InspectorResourcePresentation COMMAND inspector_resource_presentation_test)
set_perastage_test_labels(InspectorResourcePresentation
                          LAYER standard-strict
                          DOMAINS architecture gui inspection)

add_executable(inspector_source_document_test
               inspector_source_document_test.cpp
               ../gui/inspection/inspector_source_document.cpp)
target_include_directories(inspector_source_document_test PRIVATE ../gui)
add_test(NAME InspectorSourceDocument COMMAND inspector_source_document_test)
set_perastage_test_labels(InspectorSourceDocument
                          LAYER standard-strict
                          DOMAINS architecture gui inspection)

add_executable(inspector_primary_xml_test
               inspector_primary_xml_test.cpp
               ../gui/inspection/inspector_primary_xml_policy.cpp)
target_include_directories(inspector_primary_xml_test PRIVATE ../core ../gui)
add_test(NAME InspectorPrimaryXml COMMAND inspector_primary_xml_test)
set_perastage_test_labels(InspectorPrimaryXml
                          LAYER standard-strict
                          DOMAINS architecture gui inspection)

add_executable(inspector_navigation_request_test
               inspector_navigation_request_test.cpp
               ../gui/inspection/inspector_navigation_request.cpp)
target_include_directories(inspector_navigation_request_test
                           PRIVATE ../core ../gui)
add_test(NAME InspectorNavigationRequest
         COMMAND inspector_navigation_request_test)
set_perastage_test_labels(InspectorNavigationRequest
                          LAYER standard-strict
                          DOMAINS architecture gui inspection)

add_executable(inspector_nested_transition_test
               inspector_nested_transition_test.cpp
               ../gui/inspection/inspector_nested_transition.cpp)
target_include_directories(inspector_nested_transition_test
                           PRIVATE ../core ../gui)
target_link_libraries(inspector_nested_transition_test
                      PRIVATE perastage_inspection_mvr
                              perastage_inspection_gdtf
                              perastage_inspection_resource)
add_test(NAME InspectorNestedTransition
         COMMAND inspector_nested_transition_test)
set_perastage_test_labels(InspectorNestedTransition
                          LAYER standard-strict
                          DOMAINS architecture gui inspection threading)

add_executable(inspector_xml_editor_test
               inspector_xml_editor_test.cpp
               ../gui/inspection/inspector_xml_editor.cpp)
target_include_directories(inspector_xml_editor_test PRIVATE ../gui)
target_link_libraries(inspector_xml_editor_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME InspectorXmlEditor COMMAND inspector_xml_editor_test)
set_perastage_test_labels(InspectorXmlEditor
                          LAYER standard-strict
                          DOMAINS gui inspection)

add_executable(gdtf_resource_svg_bitmap_test
               gdtf_resource_svg_bitmap_test.cpp
               fixture_editor_symbol_previews_test.cpp
               support/gdtf_test_fixture_builder.cpp
               ../gui/gdtf/fixture_symbol_comparison_panel.cpp
               ../gui/gdtf/fixture_thumbnail_preview.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/symbols/fixture_symbol_availability.cpp
               ../core/symbols/fixture_symbol_svg_cache.cpp
               ../core/symbols/fixture_symbol_resource_revision.cpp
               ../core/symbols/fixture_symbol_preview_model.cpp
               ../gui/windows/symbol_preview_drawing.cpp
               ../core/symbols/Symbol2DSvg.cpp
               ../gui/gdtf/gdtf_resource_bitmap_cache.cpp
               ../gui/gdtf/svg_preview_geometry.cpp)
target_include_directories(gdtf_resource_svg_bitmap_test PRIVATE ../gui ../core)
target_include_directories(gdtf_resource_svg_bitmap_test PRIVATE support)
target_link_libraries(gdtf_resource_svg_bitmap_test
                      PRIVATE perastage_test_project_symbol_runtime perastage_uuid
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME GdtfResourceSvgBitmap COMMAND gdtf_resource_svg_bitmap_test)
set_perastage_test_labels(GdtfResourceSvgBitmap
                          LAYER standard-strict
                          DOMAINS gui inspection)

add_executable(svg_preview_geometry_test
               svg_preview_geometry_test.cpp
               ../gui/gdtf/svg_preview_geometry.cpp)
target_include_directories(svg_preview_geometry_test PRIVATE ../gui)
target_link_libraries(svg_preview_geometry_test PRIVATE tinyxml2::tinyxml2)
add_test(NAME SvgPreviewGeometry COMMAND svg_preview_geometry_test)
set_perastage_test_labels(SvgPreviewGeometry
                          LAYER standard-strict
                          DOMAINS gui inspection)

add_executable(inspector_navigation_dispatch_test
               inspector_navigation_dispatch_test.cpp
               ../gui/inspection/inspector_navigation_dispatch.cpp)
target_include_directories(inspector_navigation_dispatch_test PRIVATE ../gui)
target_link_libraries(inspector_navigation_dispatch_test
                      PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME InspectorNavigationDispatch
         COMMAND inspector_navigation_dispatch_test)
set_perastage_test_labels(InspectorNavigationDispatch
                          LAYER standard-strict
                          DOMAINS gui inspection)

add_executable(inspector_notebook_topology_test
               inspector_notebook_topology_test.cpp)
target_link_libraries(inspector_notebook_topology_test
                      PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME InspectorNotebookTopology
         COMMAND inspector_notebook_topology_test)
set_perastage_test_labels(InspectorNotebookTopology
                          LAYER standard-strict
                          DOMAINS gui inspection)

add_executable(inspector_source_context_test
               inspector_source_context_test.cpp
               ../gui/inspection/inspector_source_context.cpp)
target_include_directories(inspector_source_context_test PRIVATE ../core ../gui)
target_link_libraries(inspector_source_context_test
                      PRIVATE perastage_inspection_mvr
                              perastage_inspection_gdtf
                              perastage_inspection_resource)
add_test(NAME InspectorSourceContext COMMAND inspector_source_context_test)
set_perastage_test_labels(InspectorSourceContext
                          LAYER standard-strict
                          DOMAINS architecture gui inspection threading)

add_executable(mvr_inspection_standalone_test
               mvr_inspection_standalone_test.cpp)
target_include_directories(mvr_inspection_standalone_test PRIVATE ../core)
target_link_libraries(mvr_inspection_standalone_test PRIVATE
                      perastage_inspection_mvr)
set_property(TARGET mvr_inspection_standalone_test PROPERTY LINK_LIBRARIES
             perastage_inspection_mvr)
add_test(NAME MvrInspectionStandalone COMMAND mvr_inspection_standalone_test)
set_perastage_test_labels(MvrInspectionStandalone
                          LAYER standard-strict
                          DOMAINS architecture core zip mvr inspection)

add_library(perastage_test_diagnostics STATIC
            ../core/apppaths.cpp
            ../core/configservices.cpp
            ../core/diagnostics/DiagnosticPaths.cpp
            ../core/filesystem_path_utils.cpp
            ../core/logger.cpp)
target_include_directories(perastage_test_diagnostics PRIVATE
                           ../core
                           ../third_party)

add_library(perastage_test_path_utils STATIC
            ../core/filesystem_path_utils.cpp)
target_include_directories(perastage_test_path_utils PRIVATE ../core)

add_executable(mvr_import_resource_resolver_test
               mvr_import_resource_resolver_test.cpp
              )
target_include_directories(mvr_import_resource_resolver_test PRIVATE
                           ../core ../models ../mvr ../viewer3d)
target_link_libraries(mvr_import_resource_resolver_test PRIVATE
                      perastage_mvr_read perastage_test_path_utils)
add_test(NAME MvrImportResourceResolver COMMAND mvr_import_resource_resolver_test)

add_executable(mvr_import_reference_resolver_test
               mvr_import_reference_resolver_test.cpp
              )
target_include_directories(mvr_import_reference_resolver_test PRIVATE
                           ../core ../models ../mvr)
target_link_libraries(mvr_import_reference_resolver_test PRIVATE
                      perastage_mvr_read)
add_test(NAME MvrImportReferenceResolver
         COMMAND mvr_import_reference_resolver_test)
set_perastage_test_labels(MvrImportReferenceResolver
                          LAYER standard-strict DOMAINS mvr architecture)

add_executable(runtime_storage_test
               runtime_storage_test.cpp
               ../core/runtime_storage.cpp
               ../core/logger.cpp)
target_include_directories(runtime_storage_test PRIVATE ../core)
target_link_libraries(runtime_storage_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME RuntimeStorageTest COMMAND runtime_storage_test)


add_library(perastage_test_active_dictionary_storage STATIC
            ../core/active_dictionary_storage.cpp
            ../core/file_import_utils.cpp
            ../core/filesystem_path_utils.cpp)
target_include_directories(perastage_test_active_dictionary_storage PRIVATE ../core ../third_party)

add_library(perastage_test_gdtf_archive_reader INTERFACE)
target_link_libraries(perastage_test_gdtf_archive_reader INTERFACE
                      perastage_gdtf_read)

add_library(perastage_test_required_fixture_svg STATIC
            build_info_stub.cpp
            ../core/gdtf_mutation_audit.cpp
            ../core/symbols/fixture_symbol_resource_contract.cpp
            ../core/symbols/fixture_symbol_resolution.cpp
            ../core/symbols/PerastageSvgSymbol.cpp)
target_include_directories(perastage_test_required_fixture_svg PUBLIC ../core)
target_link_libraries(perastage_test_required_fixture_svg PUBLIC
                      perastage_gdtf_read
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)

perastage_resolve_git_bash(RESOLVED_BASH_EXECUTABLE REQUIRED_FOR_TESTING)
set(BASH_EXECUTABLE "${RESOLVED_BASH_EXECUTABLE}" CACHE FILEPATH "Resolved shell for repository policy tests" FORCE)
if(BASH_EXECUTABLE)
    add_bash_policy_test(SharedTypographyBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_shared_typography.sh LABELS standard-strict architecture core)
    add_bash_policy_test(UserManualBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_user_manual_boundary.sh LABELS standard-strict architecture help)
    add_bash_policy_test(ExternalSceneWorkflowBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_external_scene_workflow_boundary.sh LABELS standard-strict architecture cli mvr)
    add_bash_policy_test(InspectionContractBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_inspection_contract_boundary.sh LABELS standard-strict architecture core)
    add_bash_policy_test(CommandCoreBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_command_core_boundary.sh LABELS standard-strict architecture core command)
    add_bash_policy_test(CommandTextParserBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_command_text_parser_boundary.sh LABELS standard-strict architecture core command)
    add_bash_policy_test(CommandTextProcessorBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_command_text_processor_boundary.sh LABELS standard-strict architecture core command)
    add_bash_policy_test(CommandTransformBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_command_transform_boundary.sh LABELS standard-strict architecture core command)
    add_bash_policy_test(CommandSelectionBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_command_selection_boundary.sh LABELS standard-strict architecture core command)
    add_bash_policy_test(CommandSceneToolsBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_command_scene_tools_boundary.sh LABELS standard-strict architecture core command)
    add_bash_policy_test(QueryCoreBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_query_core_boundary.sh LABELS standard-strict architecture core query)
    add_bash_policy_test(CapabilityCoreBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_capability_core_boundary.sh LABELS standard-strict architecture core capability)
    add_bash_policy_test(LocalIpcBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_local_ipc_boundary.sh LABELS standard-strict architecture cli)
    add_bash_policy_test(OscBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_osc_boundary.sh LABELS standard-strict architecture command)
    add_bash_policy_test(McpAdapterBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_mcp_adapter_boundary.sh LABELS standard-strict architecture cli mcp)
    add_bash_policy_test(InspectionTargetBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_inspection_target_boundary.sh LABELS standard-strict architecture core)
    add_bash_policy_test(InspectionSerializationBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_inspection_serialization_boundary.sh LABELS standard-strict architecture core)
    add_bash_policy_test(InspectionReportSerializationBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_inspection_report_serialization_boundary.sh LABELS standard-strict architecture core inspection gdtf mvr)
    add_bash_policy_test(InspectionPackageBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_inspection_package_boundary.sh LABELS standard-strict architecture core zip security)
    add_bash_policy_test(ResourceInspectionBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_resource_inspection_boundary.sh LABELS standard-strict architecture core zip security)
    add_bash_policy_test(GdtfInspectionBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_inspection_boundary.sh LABELS standard-strict architecture core gdtf inspection)
    add_bash_policy_test(MvrInspectionBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_mvr_inspection_boundary.sh LABELS standard-strict architecture core mvr inspection)
    add_bash_policy_test(XmlSchemaValidationBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_xml_schema_validation_boundary.sh LABELS standard-strict architecture core security)
    add_repository_policy_test(OfficialValidationSchemas ${Python3_EXECUTABLE} LABELS standard-strict architecture core security ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_official_validation_schemas.py)
    add_repository_policy_test(CoreMvrCoverageReport ${Python3_EXECUTABLE} LABELS standard-strict architecture core inspection ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_core_mvr_coverage_report.py)
    add_bash_policy_test(DocsPerastageTreeModules ${CMAKE_CURRENT_SOURCE_DIR}/check_perastage_tree_modules.sh)
    add_bash_policy_test(ScenePropertySchemaBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_scene_property_schema_boundary.sh LABELS architecture core)
    add_bash_policy_test(GuiNoConfigManagerGet ${CMAKE_CURRENT_SOURCE_DIR}/check_no_configmanager_get_in_gui.sh)
    add_bash_policy_test(GuiInspectorBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_gui_inspector_boundary.sh LABELS standard-strict architecture gui inspection)
    add_bash_policy_test(InspectorNestedTransitionUi ${CMAKE_CURRENT_SOURCE_DIR}/check_inspector_nested_transition_ui.sh LABELS standard-strict architecture gui inspection)
    add_bash_policy_test(InspectorNotebookTopologyPolicy ${CMAKE_CURRENT_SOURCE_DIR}/check_inspector_notebook_topology.sh LABELS standard-strict architecture gui inspection)
    add_bash_policy_test(FixturePreviewGlContext ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_preview_gl_context.sh LABELS standard-strict architecture gui)
    add_bash_policy_test(LayoutViewerSelectionBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_viewer_selection_boundary.sh LABELS standard-strict architecture gui)
    add_bash_policy_test(MvrSceneNodeReaderBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_mvr_scene_node_reader_boundary.sh)
    add_bash_policy_test(MvrImportResourceResolverBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_mvr_import_resource_resolver_boundary.sh)
    add_bash_policy_test(MvrImportReferenceResolverBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_mvr_import_reference_resolver_boundary.sh)
    add_bash_policy_test(MvrImportProjectApplicationBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_mvr_import_project_application_boundary.sh)
    add_bash_policy_test(MvrExportResourceBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_mvr_export_resource_boundary.sh)
    add_bash_policy_test(MvrXchangeTransportBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_mvr_xchange_transport_boundary.sh)
    add_bash_policy_test(MvrExportArchiveBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_mvr_export_archive_boundary.sh)
    add_bash_policy_test(DimensionBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_dimension_boundary.sh)
    add_bash_policy_test(OpenGLLifecycleCentralized ${CMAKE_CURRENT_SOURCE_DIR}/check_opengl_lifecycle_centralized.sh)
    add_bash_policy_test(ViewerSceneReplacementLifecycle ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer_scene_replacement_lifecycle.sh)
    add_bash_policy_test(Viewer3DInteractionPolicyBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer3d_interaction_policy_boundary.sh)
    add_bash_policy_test(Viewer3DRuntimePolicyBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer3d_runtime_policy_boundary.sh)
    add_bash_policy_test(Viewer3DToolSessionBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer3d_tool_session_boundary.sh)
    add_bash_policy_test(Viewer3DRawDragAnchor ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer3d_raw_drag_anchor.sh)
    add_bash_policy_test(TrussAttachmentCoreBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_truss_attachment_core_boundary.sh)
    add_bash_policy_test(Layout2DRasterizationBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_2d_rasterization_boundary.sh)
    add_bash_policy_test(Layout2DViewCaptureBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_2d_view_capture_boundary.sh)
    add_bash_policy_test(LayoutViewerInteractionBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_viewer_interaction_boundary.sh)
    add_bash_policy_test(LayoutViewerViewportBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_viewer_viewport_boundary.sh LABELS standard-strict architecture gui)
    add_bash_policy_test(Viewer2DStateOwnershipBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer2d_state_ownership_boundary.sh)
    add_bash_policy_test(Viewer2DInteractionSessionBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer2d_interaction_session_boundary.sh)
    add_bash_policy_test(Viewer2DDecisionPolicyBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer2d_decision_policy_boundary.sh)
    add_bash_policy_test(Viewer2DRuntimeStateBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer2d_runtime_state_boundary.sh)
    add_bash_policy_test(Viewer2DToolSessionsBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer2d_tool_sessions_boundary.sh)
    add_bash_policy_test(Viewer2DRenderPlanBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer2d_render_plan_boundary.sh)
    add_bash_policy_test(Viewer2DRenderToRGBAFboBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer2d_render_to_rgba_fbo_boundary.sh)
    add_bash_policy_test(Viewer2DFboCaptureDiagnostics ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer2d_fbo_capture_diagnostics.sh)
    add_bash_policy_test(LayoutPreviewFailureDiagnostics ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_preview_failure_diagnostics.sh)
    add_bash_policy_test(LayoutProjectLoadCacheReset ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_project_load_cache_reset.sh)
    add_bash_policy_test(FixtureSymbolSvgCacheBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_symbol_svg_cache_boundary.sh)
    add_bash_policy_test(FixtureSymbolAvailabilityBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_symbol_availability_boundary.sh)
    add_bash_policy_test(FixtureSymbolPreviewBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_symbol_preview_boundary.sh LABELS perastage-extension architecture gui symbols)
    add_bash_policy_test(FixtureSymbolResolutionBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_symbol_resolution_boundary.sh LABELS standard-strict architecture core gdtf symbols)
    add_bash_policy_test(FixtureSymbolResourceContractBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_symbol_resource_contract_boundary.sh LABELS standard-strict architecture gdtf)
    add_bash_policy_test(FixtureSymbolOwnership ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_symbol_ownership.sh LABELS standard-strict architecture core gdtf symbols)
    add_bash_policy_test(FixtureSymbolSourceArchitecture ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_symbol_source_architecture.sh)
    add_bash_policy_test(FixtureSymbolCaptureIsolation ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_symbol_capture_isolation.sh)
    add_bash_policy_test(ResourceReferenceCacheKey ${CMAKE_CURRENT_SOURCE_DIR}/check_resource_reference_cache_key.sh)
    add_bash_policy_test(FixtureSymbolPreparationArchitecture ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_symbol_preparation_architecture.sh)
    add_bash_policy_test(FixtureSymbol3DRefresh ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_symbol_3d_refresh.sh)
    add_bash_policy_test(LayoutViewerFitLifecycle ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_viewer_fit_lifecycle.sh)
    add_bash_policy_test(LibraryUserDataPolicy ${CMAKE_CURRENT_SOURCE_DIR}/check_library_user_data_policy.sh)
    add_bash_policy_test(DictionaryPathsPolicy ${CMAKE_CURRENT_SOURCE_DIR}/check_dictionary_paths.sh)
    add_bash_policy_test(DictionarySnapshotServiceBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_dictionary_snapshot_service_boundary.sh LABELS standard-strict architecture core)
    add_bash_policy_test(GdtfMetadataSummaryBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_metadata_summary_boundary.sh)
    add_bash_policy_test(GdtfDocumentMutationBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_document_mutation_boundary.sh)
    add_bash_policy_test(GdtfMetadataPanelBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_metadata_panel_boundary.sh)
    add_bash_policy_test(GdtfReusablePanelsBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_reusable_panels_boundary.sh)
    add_bash_policy_test(GdtfEditorPanelBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_editor_panel_boundary.sh)
    add_bash_policy_test(GdtfEditorCoreBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_editor_core_boundary.sh)
    add_bash_policy_test(GdtfEditorCheckpoint08ABinding ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_editor_checkpoint08a_binding.sh)
    add_bash_policy_test(GdtfEditorCheckpoint08E2ModeBrowser ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_editor_checkpoint08e2_mode_browser.sh)
    add_bash_policy_test(GdtfEditorCheckpoint08E3WheelAttributeInspector ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_editor_checkpoint08e3_wheel_attribute_inspector.sh)
    add_bash_policy_test(ProjectRestoreImportOptions ${CMAKE_CURRENT_SOURCE_DIR}/check_project_restore_import_options.sh)
    add_bash_policy_test(SecureStoreBuildPolicy ${CMAKE_CURRENT_SOURCE_DIR}/check_securestore_build_policy.sh LABELS secure-store security release-gate)
    add_bash_policy_test(CMakePresetPolicy ${CMAKE_CURRENT_SOURCE_DIR}/check_cmake_preset_policy.sh LABELS cmake policy release-gate)
    add_bash_policy_test(LinuxSetupEntrypoint ${CMAKE_CURRENT_SOURCE_DIR}/check_linux_setup_entrypoint.sh LABELS linux cmake policy)
    add_bash_policy_test(WindowsNinjaX64Policy ${CMAKE_CURRENT_SOURCE_DIR}/check_windows_ninja_x64_policy.sh LABELS windows x64 release-gate)
    add_bash_policy_test(WindowsVcpkgResolver ${CMAKE_CURRENT_SOURCE_DIR}/check_windows_vcpkg_resolver.sh LABELS windows cmake release-gate)
    add_bash_policy_test(CiCMakeLanguagePolicy ${CMAKE_CURRENT_SOURCE_DIR}/check_ci_cmake_language_policy.sh LABELS ci cmake release-gate)
    add_bash_policy_test(ReleaseGatePolicyPortability ${CMAKE_CURRENT_SOURCE_DIR}/check_release_gate_policy_portability.sh LABELS ci policy release-gate)
    add_bash_policy_test(PythonResolvedInterpreterPolicy ${CMAKE_CURRENT_SOURCE_DIR}/check_python_resolved_interpreter_policy.sh LABELS standard-strict policy)
    add_bash_policy_test(LocalizationContractBoundaries ${CMAKE_CURRENT_SOURCE_DIR}/check_localization_contract_boundaries.sh LABELS localization policy release-gate)
endif()

add_executable(layout_viewer_interaction_session_test
               layout_viewer_interaction_session_test.cpp
               ../gui/layout_viewer_interaction_session.cpp)
target_include_directories(layout_viewer_interaction_session_test PRIVATE
                           ../core ../core/layouts ../core/print ../gui)
add_test(NAME LayoutViewerInteractionSession
         COMMAND layout_viewer_interaction_session_test)
set_perastage_test_labels(LayoutViewerInteractionSession
                          LAYER standard-strict DOMAINS gui architecture)

add_executable(layout_viewer_selection_state_test
               layout_viewer_selection_state_test.cpp
               ../gui/layout_viewer_selection_state.cpp)
target_include_directories(layout_viewer_selection_state_test PRIVATE ../gui ../core)
add_test(NAME LayoutViewerSelectionState
         COMMAND layout_viewer_selection_state_test)
set_perastage_test_labels(LayoutViewerSelectionState
                          LAYER standard-strict DOMAINS gui architecture)

add_executable(layout_viewer_viewport_state_test
               layout_viewer_viewport_state_test.cpp
               ../gui/layout_viewer_viewport_state.cpp)
target_include_directories(layout_viewer_viewport_state_test PRIVATE ../gui)
add_test(NAME LayoutViewerViewportState
         COMMAND layout_viewer_viewport_state_test)
set_perastage_test_labels(LayoutViewerViewportState
                          LAYER standard-strict DOMAINS gui architecture)

if(Python3_Interpreter_FOUND)
    add_repository_policy_test(LayoutViewerSelectionStability ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_viewer_selection_stability.py
                               LABELS standard-strict regression gui)
    add_repository_policy_test(InteractiveTransformPresentation ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_interactive_transform_presentation.py
                               LABELS standard-strict policy architecture)
    add_repository_policy_test(SourceFileSize ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_source_file_size.py
                               LABELS standard-strict policy architecture)
    add_repository_policy_test(SourceFileSizeFixtures ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_source_file_size_test.py -v
                               LABELS standard-strict policy architecture)
    add_repository_policy_test(RepositoryHygiene ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_repository_hygiene.py
                               LABELS standard-strict policy architecture)
    add_repository_policy_test(RepositoryHygieneFixtures ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_repository_hygiene_test.py -v
                               LABELS standard-strict policy architecture)
    add_repository_policy_test(WindowsSetupEntrypoint ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_windows_setup_entrypoint.py
                               LABELS windows cmake policy)
    add_repository_policy_test(WindowsMsixPackaging ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_windows_msix_packaging.py -v
                               LABELS windows packaging release-gate)
    add_repository_policy_test(RepositoryStructureBaseline ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_repository_structure_baseline.py
                               LABELS standard-strict policy cmake)
    add_repository_policy_test(ProjectLicenseHygiene ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_project_license_hygiene.py
                               LABELS standard-strict policy packaging)
    add_repository_policy_test(ThirdPartyNoticeIntegrity ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_third_party_notice_integrity.py
                               LABELS standard-strict policy packaging)
    add_repository_policy_test(VcpkgNoticeGeneration ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_vcpkg_notice_generation.py
                               LABELS standard-strict policy packaging cmake)
    add_repository_policy_test(RepositoryStructureBaselineFixtures ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_repository_structure_baseline_fixtures.py
                               LABELS standard-strict policy cmake)
    add_repository_policy_test(DependencyDiscoveryOwnership ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_dependency_discovery_ownership.py
                               LABELS standard-strict policy cmake)
    add_repository_policy_test(DependencyGovernance ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_dependency_governance.py
                               LABELS standard-strict policy dependencies)
    add_repository_policy_test(DependencyReviewWorkflow ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_dependency_review_workflow.py
                               LABELS standard-strict policy dependencies ci)
    add_repository_policy_test(LocalizationBuildOwnership ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_localization_build_ownership.py
                               LABELS standard-strict policy cmake localization)
    add_repository_policy_test(RuntimeResourceStagingOwnership ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_runtime_resource_staging_ownership.py
                               LABELS standard-strict policy cmake)
    add_repository_policy_test(UserManualStaging ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_user_manual_staging.py --cmake ${CMAKE_COMMAND}
                               LABELS standard-strict policy cmake)
    add_repository_policy_test(InstallationOwnership ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_installation_ownership.py
                               LABELS standard-strict policy cmake)
    add_repository_policy_test(PackagingOwnership ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_packaging_ownership.py
                               LABELS standard-strict policy cmake)
    add_repository_policy_test(CliPackageRuntime ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_cli_package_runtime.py
                               LABELS standard-strict policy cli packaging)
    add_repository_policy_test(PlatformCMakeOwnership ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_platform_cmake_ownership.py
                               LABELS standard-strict policy cmake)
    add_repository_policy_test(RootCMakeOrchestration ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_root_cmake_orchestration.py
                               LABELS standard-strict policy cmake)
    add_repository_policy_test(IncludeDirectoryOwnership ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_include_directory_ownership.py
                               LABELS standard-strict policy cmake)
    add_repository_policy_test(ModuleDependencyDirections ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_module_dependency_directions.py
                               LABELS standard-strict policy architecture)
    add_repository_policy_test(ApplicationBootstrapOwnership ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_application_bootstrap_ownership.py
                               LABELS standard-strict policy architecture cmake)
    add_repository_policy_test(CliBoundary ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_cli_boundary.py
                               LABELS standard-strict policy architecture cmake cli)
    add_repository_policy_test(CliBoundaryFixtures ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_cli_boundary_fixtures.py -v
                               LABELS standard-strict policy architecture cmake cli)
    add_repository_policy_test(ModuleDependencyDirectionFixtures ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_module_dependency_directions_fixtures.py -v
                               LABELS standard-strict policy architecture)
    add_repository_policy_test(DocsLinks ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_docs_links.py)
    add_repository_policy_test(DocsLinksFixtures ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_docs_links_fixtures.py
                               LABELS standard-strict policy help)
    # This aggregate validates the full corpus for every mutation, including on Windows.
    set_tests_properties(DocsLinksFixtures PROPERTIES TIMEOUT 240)
    add_repository_policy_test(TestTargetsNoSourceRootIncludes ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_test_targets_no_source_root_includes.py
                               LABELS standard-strict policy cmake)
    add_repository_policy_test(MacosSdkCacheGuard ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_macos_sdk_cache_guard.py)
    add_repository_policy_test(WxFilesystemPathBoundaries ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_wx_filesystem_path_boundaries.py)
    add_repository_policy_test(ReleaseWorkflowsUntouched ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_release_workflows_untouched.py)
    add_repository_policy_test(BashTestRegistration ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_bash_test_registration.py)
    add_repository_policy_test(WindowsPowerShellTestRegistration ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_windows_powershell_test_registration.py
                               LABELS standard-strict policy windows)
    add_repository_policy_test(WindowsDebugToolPreflight ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_windows_debug_tool_preflight.py)
    add_repository_policy_test(CMakeToolchainValidator ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_validate_cmake_toolchain.py)
    add_repository_policy_test(CiCMakeLanguagePolicyFixtures ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_ci_cmake_language_policy_fixtures.py --bash ${BASH_EXECUTABLE})
    add_repository_policy_test(WindowsNinjaX64PolicyFixtures ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_windows_ninja_x64_policy_fixtures.py --bash ${BASH_EXECUTABLE}
                               LABELS standard-strict policy windows)
    add_repository_policy_test(PolicyWorkingDirectories ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_policy_working_directories.py --bash ${BASH_EXECUTABLE})
    add_repository_policy_test(MissingRipgrepBehavior ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_missing_ripgrep_behavior.py --bash ${BASH_EXECUTABLE})
    add_repository_policy_test(CtestFailureSummary ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_summarize_ctest_failures.py)
    add_repository_policy_test(CtestResultSummary ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_summarize_ctest_results.py
                               LABELS standard-strict policy ci)
    add_repository_policy_test(UnresolvedPythonInvocations ${Python3_EXECUTABLE}
                               ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_unresolved_python_invocations.py
                               LABELS standard-strict policy)
    add_repository_policy_test(GitBashResolverContract ${CMAKE_COMMAND}
                               ARGS -DREPO_ROOT=${CMAKE_SOURCE_DIR} -DBASH_EXECUTABLE=${BASH_EXECUTABLE} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_git_bash_resolver.cmake
                               LABELS standard-strict policy windows)
    if(WIN32)
        find_program(PERASTAGE_POWERSHELL_51 powershell.exe)
        if(PERASTAGE_POWERSHELL_51)
            add_repository_policy_test(PowerShellNativeCaptureWindowsPowerShell ${Python3_EXECUTABLE}
                                       ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_powershell_native_command_capture.py --powershell ${PERASTAGE_POWERSHELL_51}
                                       LABELS standard-strict policy windows)
        endif()
        find_program(PERASTAGE_POWERSHELL_7 pwsh.exe)
        if(PERASTAGE_POWERSHELL_7)
            add_repository_policy_test(PowerShellNativeCapturePowerShell7 ${Python3_EXECUTABLE}
                                       ARGS ${CMAKE_CURRENT_SOURCE_DIR}/check_powershell_native_command_capture.py --powershell ${PERASTAGE_POWERSHELL_7}
                                       LABELS standard-strict policy windows)
        endif()
    endif()
endif()

link_libraries(perastage_test_active_dictionary_storage)

include_directories(
    .
    ../core
    ../core/layouts
    ../core/print
    ../models
    ../mvr
    ../gui
    ../third_party
    ../viewer2d
    ../viewer2d/pdf
    ../viewer3d
    ../viewer3d/interfaces
    ../viewer3d/resources
    ../viewer3d/culling
    ../viewer3d/labels
    ../viewer3d/picking
    ../viewer3d/render
)



add_executable(localization_app_language_test
               localization_app_language_test.cpp
               ../core/localization/app_language.cpp
               ../core/localization/localization_manager.cpp
               localization_diagnostic_logger_stub.cpp)
target_include_directories(localization_app_language_test PRIVATE ../core ../third_party)
target_compile_definitions(localization_app_language_test PRIVATE
                           PERASTAGE_ENABLE_LOCALIZATION=$<BOOL:${PERASTAGE_ENABLE_LOCALIZATION}>)
target_link_libraries(localization_app_language_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME LocalizationAppLanguage COMMAND localization_app_language_test)


if(PERASTAGE_ENABLE_LOCALIZATION)
    add_executable(localization_catalog_integration_test
                   localization_catalog_integration_test.cpp
                   ../gui/localized_unit_labels.cpp
                   ../core/localization/app_language.cpp
                   ../core/localization/localization_manager.cpp
                   localization_diagnostic_logger_stub.cpp)
    target_include_directories(localization_catalog_integration_test PRIVATE ../core ../gui ../third_party)
    target_compile_definitions(localization_catalog_integration_test PRIVATE
                               PERASTAGE_ENABLE_LOCALIZATION=$<BOOL:${PERASTAGE_ENABLE_LOCALIZATION}>)
    target_link_libraries(localization_catalog_integration_test PRIVATE ${wxWidgets_LIBRARIES})
    add_dependencies(localization_catalog_integration_test perastage_translations)
    add_test(NAME LocalizationCatalogIntegration COMMAND localization_catalog_integration_test)
    set_tests_properties(LocalizationCatalogIntegration PROPERTIES
                         ENVIRONMENT "PERASTAGE_LOCALE_ROOT=${PERASTAGE_GENERATED_LOCALE_DIR}")
    add_test(NAME GettextHelperRegression
             COMMAND "${CMAKE_COMMAND}"
                     "-DHELPER_SCRIPT=${CMAKE_SOURCE_DIR}/cmake/PerastageCompileGettextCatalog.cmake"
                     "-DMSGFMT_EXECUTABLE=${PERASTAGE_MSGFMT_EXECUTABLE}"
                     "-DGETTEXT_BIN_DIR=${PERASTAGE_MSGFMT_DIRECTORY}"
                     "-DINPUT_PO=${CMAKE_SOURCE_DIR}/resources/locale/es/LC_MESSAGES/perastage.po"
                     "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}"
                     -P "${CMAKE_CURRENT_SOURCE_DIR}/PerastageGettextHelperRegression.cmake")
endif()


add_executable(dictionary_editor_state_test dictionary_editor_state_test.cpp)
target_include_directories(dictionary_editor_state_test PRIVATE ../gui)
add_test(NAME DictionaryEditorState COMMAND dictionary_editor_state_test)


add_executable(wx_path_utils_test wx_path_utils_test.cpp
               ../core/wx_path_utils.cpp)
target_include_directories(wx_path_utils_test PRIVATE ../core)
target_link_libraries(wx_path_utils_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME WxPathUtilsRoundTrip COMMAND wx_path_utils_test)

add_executable(platform_locale_test
               platform_locale_test.cpp
               ../core/platform_locale.cpp)
target_include_directories(platform_locale_test PRIVATE ../core)
add_test(NAME PlatformLocaleSetup COMMAND platform_locale_test)

add_executable(trussloader_validation_test
               trussloader_validation_test.cpp
               build_info_stub.cpp
               ../core/apppaths.cpp
               ../core/diagnostics/DiagnosticPaths.cpp
               ../core/filesystem_path_utils.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/geometry_bounds_resolver.cpp
               ../core/logger.cpp
               ../core/runtime_storage.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/trussloader.cpp
               ../core/wx_path_utils.cpp
               ../models/truss.cpp)
target_sources(trussloader_validation_test PRIVATE
               ../viewer3d/loader3ds.cpp ../viewer3d/loaderglb.cpp)
target_include_directories(trussloader_validation_test PRIVATE
                           . ../core ../models ../viewer3d ../third_party)
target_link_libraries(trussloader_validation_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME TrussLoaderValidation COMMAND trussloader_validation_test)

add_executable(truss_creation_source_test
               truss_creation_source_test.cpp
               ../gui/truss_creation_source.cpp
               ../core/filesystem_path_utils.cpp
               ../models/truss.cpp)
target_include_directories(truss_creation_source_test PRIVATE
                           . ../core ../gui ../models ../third_party)
add_test(NAME TrussCreationSource COMMAND truss_creation_source_test)

add_executable(rigging_weight_validation_test
               rigging_weight_validation_test.cpp)
target_include_directories(rigging_weight_validation_test PRIVATE ../gui)
add_test(NAME RiggingWeightValidation COMMAND rigging_weight_validation_test)

add_executable(preview_resource_test
               preview_resource_test.cpp
               ../gui/preview_resource.cpp
               ../core/filesystem_path_utils.cpp
               ../models/truss.cpp)
target_include_directories(preview_resource_test PRIVATE
                           . ../core ../gui ../models)
add_test(NAME PreviewResourceDispatch COMMAND preview_resource_test)

add_executable(mvr_merge_analyzer_applier_test
               mvr_merge_analyzer_applier_test.cpp
               ../gui/mainwindow/controllers/mvr_merge_access.cpp
               ../mvr/mvr_merge_analyzer.cpp
               ../mvr/mvr_merge_applier.cpp
               ../mvr/mvr_merge_resource_rewriter.cpp
               ../mvr/mvrscenemerger.cpp
               ../core/diagnostics/DiagnosticPaths.cpp
               ../core/filesystem_path_utils.cpp
               ../core/logger.cpp
               ../core/runtime_storage.cpp
               ../models/mvrscene.cpp)
target_include_directories(mvr_merge_analyzer_applier_test PRIVATE ../gui/mainwindow/controllers)
target_link_libraries(mvr_merge_analyzer_applier_test PRIVATE perastage_mvr_read perastage_scene_organization)
add_test(NAME MvrMergeAnalyzerApplier COMMAND mvr_merge_analyzer_applier_test)

add_executable(matrixutils_test matrixutils_test.cpp)
target_include_directories(matrixutils_test PRIVATE ../models ../core)
add_test(NAME MatrixUtilsParsingAndComposition COMMAND matrixutils_test)

add_executable(scene_grouping_test scene_grouping_test.cpp
    ../core/scene_grouping.cpp ../core/scene_node_operations.cpp
    ../models/mvrscene.cpp
)
target_include_directories(scene_grouping_test PRIVATE ../core ../models)
add_test(NAME SceneGroupingPreservesTransforms COMMAND scene_grouping_test)

add_executable(scene_transform_integrity_test scene_transform_integrity_test.cpp
    ../core/scene_transform_integrity.cpp
    ../models/mvrscene.cpp
)
target_include_directories(scene_transform_integrity_test PRIVATE ../core ../models)
add_test(NAME SceneTransformIntegrity COMMAND scene_transform_integrity_test)

add_executable(scene_node_operations_test scene_node_operations_test.cpp
    ../core/scene_grouping.cpp ../core/scene_node_operations.cpp
    ../models/mvrscene.cpp
)
target_include_directories(scene_node_operations_test PRIVATE ../core ../models)
add_test(NAME SceneNodeOperations COMMAND scene_node_operations_test)

add_executable(magnet_snap_test magnet_snap_test.cpp
    ../core/magnet_snap.cpp
    ../core/truss_attachment_paths.cpp
    ../core/truss_attachment_candidates.cpp
    ../core/truss_screen_snap.cpp
    ../core/geometry_bounds_resolver.cpp
    ../core/filesystem_path_utils.cpp
    ../core/scene_grouping.cpp ../core/scene_node_operations.cpp
    ../models/mvrscene.cpp
    ../viewer3d/loader3ds.cpp ../viewer3d/loaderglb.cpp
)
target_include_directories(magnet_snap_test PRIVATE ../core ../models ../viewer3d ../third_party)
target_link_libraries(magnet_snap_test PRIVATE perastage_archive_zip_directory
                      perastage_gdtf_read
                      tinyxml2::tinyxml2 ${wxWidgets_LIBRARIES})
add_test(NAME MagnetSnapCore COMMAND magnet_snap_test)
set_tests_properties(MagnetSnapCore PROPERTIES ENVIRONMENT "PERASTAGE_PLACEMENT_PERF=1")

add_executable(truss_attachment_paths_test truss_attachment_paths_test.cpp
    ../core/truss_attachment_paths.cpp
    ../core/filesystem_path_utils.cpp
    ../models/mvrscene.cpp
    ../viewer3d/loader3ds.cpp ../viewer3d/loaderglb.cpp)
target_include_directories(truss_attachment_paths_test PRIVATE ../core ../models ../viewer3d ../third_party)
target_link_libraries(truss_attachment_paths_test PRIVATE
                      perastage_archive_zip_directory perastage_gdtf_read tinyxml2::tinyxml2
                      ${wxWidgets_LIBRARIES})
add_test(NAME TrussAttachmentPaths COMMAND truss_attachment_paths_test)

add_executable(truss_screen_snap_test truss_screen_snap_test.cpp
    ../core/truss_screen_snap.cpp)
target_include_directories(truss_screen_snap_test PRIVATE ../core)
add_test(NAME TrussScreenSnapMath COMMAND truss_screen_snap_test)

add_executable(hang_line_screen_projection_test
    hang_line_screen_projection_test.cpp
    ../viewer_common/screen_line_projection.cpp)
target_include_directories(hang_line_screen_projection_test PRIVATE
                           ../viewer_common)
add_test(NAME HangLineScreenProjection COMMAND hang_line_screen_projection_test)

add_executable(rdp_simplifier_test
               rdp_simplifier_test.cpp
               ../core/geometry/RdpSimplifier.cpp)
target_include_directories(rdp_simplifier_test PRIVATE ../core)
add_test(NAME RdpSimplifierGeometry COMMAND rdp_simplifier_test)

add_executable(pdf_font_metrics_test pdf_font_metrics_test.cpp)
target_link_libraries(pdf_font_metrics_test PRIVATE perastage_typography)
target_compile_definitions(pdf_font_metrics_test PRIVATE PERASTAGE_TEST_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resources")
add_test(NAME PdfFontMetricsEncoding COMMAND pdf_font_metrics_test)

add_executable(system_font_test system_font_test.cpp)
target_link_libraries(system_font_test PRIVATE perastage_typography)
target_compile_definitions(system_font_test PRIVATE
    PERASTAGE_TEST_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resources"
    PERASTAGE_SYSTEM_FONT_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/system_fonts")
add_test(NAME SystemFontCatalog COMMAND system_font_test)
set_tests_properties(SystemFontCatalog PROPERTIES LABELS "typography;pdf")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME FontconfigCatalogRefresh COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_fontconfig_refresh.py" "$<TARGET_FILE:system_font_test>")
    set_tests_properties(FontconfigCatalogRefresh PROPERTIES LABELS "typography")
endif()

add_executable(layout_pdf_symbol_usage_test
               layout_pdf_symbol_usage_test.cpp
               ../viewer2d/pdf/layout_pdf_symbol_usage.cpp)
target_include_directories(layout_pdf_symbol_usage_test PRIVATE
                           ../viewer2d ../viewer2d/pdf)
add_test(NAME LayoutPdfSymbolUsage COMMAND layout_pdf_symbol_usage_test)

find_package(Threads REQUIRED)
add_executable(layout_legend_pdf_test
    layout_legend_pdf_test.cpp layout_legend_pdf_resources_stub.cpp
    ../viewer2d/fixture_label_glyphs.cpp
    ../viewer2d/pdf/layout_pdf_text_renderer.cpp
    ../core/units/units.cpp
    ../viewer2d/pdf/layout_pdf_exporter.cpp
    ../viewer2d/pdf/layout_pdf_event_table_renderer.cpp
    ../viewer2d/pdf/layout_pdf_legend_renderer.cpp
    ../viewer2d/legend_composition_adapter.cpp
    ../viewer2d/pdf/layout_pdf_symbol_usage.cpp
    ../viewer2d/pdf/pdf_draw_commands.cpp
    ../viewer2d/pdf/pdf_objects.cpp
    ../viewer2d/pdf/pdf_unicode_fonts.cpp
    ../viewer2d/pdf/pdf_writer.cpp
    ../viewer2d/viewer2dcommandrenderer.cpp)
target_include_directories(layout_legend_pdf_test PRIVATE
    ../viewer2d ../viewer2d/pdf ../core ../core/layouts ../core/printing
    ../models ../gui ../viewer_common ../viewer3d ../third_party)
target_compile_definitions(layout_legend_pdf_test PRIVATE
    PERASTAGE_TEST_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resources"
    PERASTAGE_SYSTEM_FONT_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures/system_fonts")
target_link_libraries(layout_legend_pdf_test PRIVATE Threads::Threads perastage_project_archive_publication
    perastage_typography perastage_legend_composition ${wxWidgets_LIBRARIES})
if(TARGET ZLIB::ZLIB)
    target_link_libraries(layout_legend_pdf_test PRIVATE ZLIB::ZLIB)
endif()
add_test(NAME LayoutLegendPdf COMMAND layout_legend_pdf_test)
set_tests_properties(LayoutLegendPdf PROPERTIES TIMEOUT 60)

add_executable(legend_composition_test legend_composition_test.cpp
    ../viewer2d/legend_composition_adapter.cpp ../core/utf8_utils.cpp)
target_include_directories(legend_composition_test PRIVATE ../core ../viewer2d)
target_link_libraries(legend_composition_test PRIVATE perastage_legend_composition)
target_compile_definitions(legend_composition_test PRIVATE
    PERASTAGE_TEST_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resources")
add_test(NAME LegendComposition COMMAND legend_composition_test)
add_executable(layout_legend_cache_test layout_legend_cache_test.cpp
    ../core/layouts/LayoutTemplateSerializer.cpp)
target_include_directories(layout_legend_cache_test PRIVATE ../core ../gui ../third_party)
target_link_libraries(layout_legend_cache_test PRIVATE perastage_legend_composition)
add_test(NAME LayoutLegendCache COMMAND layout_legend_cache_test)

add_executable(layout_legend_history_test layout_legend_history_test.cpp
    layout_viewer_state_panel_stubs.cpp ../viewer2d/viewer2dstate.cpp
    layout_legend_source_stubs.cpp ../gui/layoutlegenditems.cpp ../gui/legendutils.cpp
    ../core/configmanager.cpp ../core/configservices.cpp
    ../core/layouts/LayoutManager.cpp ../core/layouts/LayoutImageResourceRegistry.cpp
    ../core/layouts/LayoutDefaultsLoader.cpp ../core/layouts/LayoutCollection.cpp
    ../core/layouts/LayoutTemplatePackageService.cpp ../core/layouts/LayoutTemplateSerializer.cpp
    ../core/projectutils.cpp ../core/runtime_storage.cpp ../core/library/library_bootstrap.cpp
    ../core/logger.cpp ../models/mvrscene.cpp mvr_io_stubs.cpp)
target_include_directories(layout_legend_history_test PRIVATE . ../core ../gui ../third_party
    ../viewer2d ../viewer3d ../viewer_common ../core/print)
target_link_libraries(layout_legend_history_test PRIVATE perastage_scene_organization ${wxWidgets_LIBRARIES} perastage_mvr_core_support)
add_test(NAME LayoutLegendHistory COMMAND layout_legend_history_test)

add_executable(layout_document_edit_test layout_document_edit_test.cpp
    ../core/layouts/LayoutDocumentEdit.cpp ../core/layouts/LayoutManagerDocumentEdit.cpp
    ../core/alignment_geometry.cpp
    ../gui/layout_viewer_selection_state.cpp
    layout_viewer_state_panel_stubs.cpp ../viewer2d/viewer2dstate.cpp
    layout_legend_source_stubs.cpp ../gui/layoutlegenditems.cpp ../gui/legendutils.cpp
    ../core/configmanager.cpp ../core/configservices.cpp
    ../core/layouts/LayoutManager.cpp ../core/layouts/LayoutImageResourceRegistry.cpp
    ../core/layouts/LayoutDefaultsLoader.cpp ../core/layouts/LayoutCollection.cpp
    ../core/layouts/LayoutTemplatePackageService.cpp ../core/layouts/LayoutTemplateSerializer.cpp
    ../core/projectutils.cpp ../core/runtime_storage.cpp ../core/library/library_bootstrap.cpp
    ../core/logger.cpp ../models/mvrscene.cpp mvr_io_stubs.cpp)
target_include_directories(layout_document_edit_test PRIVATE . ../core ../gui ../third_party
    ../viewer2d ../viewer3d ../viewer_common ../core/print)
target_link_libraries(layout_document_edit_test PRIVATE perastage_scene_organization ${wxWidgets_LIBRARIES} perastage_mvr_core_support)
add_test(NAME LayoutDocumentEdit COMMAND layout_document_edit_test)
set_perastage_test_labels(LayoutDocumentEdit LAYER standard-strict DOMAINS layout project geometry gui)
add_bash_policy_test(LayoutDocumentAlignmentBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_document_alignment_boundary.sh
    LABELS "architecture;layout;gui")
add_bash_policy_test(LayoutPropertiesBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_properties_boundary.sh
    LABELS "architecture;layout;gui")

add_executable(layout_legend_preview_test layout_legend_preview_test.cpp
    layout_legend_pdf_resources_stub.cpp ../gui/layoutlegendrenderer.cpp ../gui/document_text_renderer.cpp
    ../viewer2d/legend_composition_adapter.cpp
    ../viewer2d/pdf/layout_pdf_event_table_renderer.cpp
    ../viewer2d/pdf/layout_pdf_legend_renderer.cpp
    ../viewer2d/pdf/pdf_unicode_fonts.cpp ../viewer2d/pdf/pdf_objects.cpp
    ../viewer2d/pdf/pdf_draw_commands.cpp)
target_include_directories(layout_legend_preview_test PRIVATE ../gui ../viewer2d ../viewer2d/pdf
    ../core/layouts ../core/print ../models ../viewer_common ../viewer3d ../third_party)
target_compile_definitions(layout_legend_preview_test PRIVATE
    PERASTAGE_TEST_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resources")
target_link_libraries(layout_legend_preview_test PRIVATE perastage_legend_composition
    perastage_typography ${wxWidgets_LIBRARIES})
if(TARGET ZLIB::ZLIB)
    target_link_libraries(layout_legend_preview_test PRIVATE ZLIB::ZLIB)
endif()
add_bash_policy_test(LayoutContentBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_content_boundary.sh LABELS "architecture;layout")
add_bash_policy_test(LegendCompositionBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_legend_composition_boundary.sh
    LABELS "architecture;layout;pdf")

add_bash_policy_test(LayoutLabelPresentationBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_label_presentation_boundary.sh
    LABELS "architecture;layout;pdf")

add_executable(fixture_label_overrides_reconcile_test
               fixture_label_overrides_reconcile_test.cpp
               layout_fixture_label_presentation_test.cpp
               ../core/units/units.cpp
               ../core/layouts/LayoutLabelCommands.cpp
               ../viewer2d/fixture_label_presentation.cpp
               ../viewer2d/interaction/viewer2d_navigation_policy.cpp
               ../viewer2d/viewer2d_coordinate_math.cpp
               ../viewer2d/fixture_label_style.cpp
               ../viewer2d/fixture_label_composition.cpp
               ../viewer2d/fixture_label_glyphs.cpp
               ../viewer2d/fixture_label_overrides.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/layouts/LayoutManager.cpp
               ../core/layouts/LayoutImageResourceRegistry.cpp
               ../core/layouts/LayoutDefaultsLoader.cpp
               ../core/layouts/LayoutCollection.cpp
               ../core/layouts/LayoutTemplatePackageService.cpp
               ../core/layouts/LayoutTemplateSerializer.cpp
               ../core/projectutils.cpp
               ../core/runtime_storage.cpp
               ../core/library/library_bootstrap.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               mvr_io_stubs.cpp)
target_include_directories(fixture_label_overrides_reconcile_test PRIVATE
                           . ../core ../third_party)
target_link_libraries(fixture_label_overrides_reconcile_test PRIVATE perastage_gdtf_resolution_resources
                      ${wxWidgets_LIBRARIES} perastage_typography)
add_test(NAME FixtureLabelOverridesReconcile
         COMMAND fixture_label_overrides_reconcile_test)

add_executable(pdf_writer_test
               pdf_writer_test.cpp
               ../viewer2d/pdf/pdf_draw_commands.cpp
               ../viewer2d/pdf/pdf_unicode_fonts.cpp
               ../viewer2d/pdf/pdf_objects.cpp
               ../viewer2d/pdf/pdf_writer.cpp)
target_include_directories(pdf_writer_test PRIVATE .)
target_link_libraries(pdf_writer_test PRIVATE perastage_project_archive_publication perastage_typography)
if(TARGET ZLIB::ZLIB)
    target_link_libraries(pdf_writer_test PRIVATE ZLIB::ZLIB)
endif()
add_test(NAME PdfWriterSerialization COMMAND pdf_writer_test)

add_executable(fixture_table_parser_test
               fixture_table_parser_test.cpp
               ../gui/fixturetable/fixture_table_parser.cpp)
target_include_directories(fixture_table_parser_test PRIVATE ../gui)
target_link_libraries(fixture_table_parser_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME FixtureTableParser COMMAND fixture_table_parser_test)

add_executable(truss_table_edit_service_test
               truss_table_edit_service_test.cpp
               ../gui/dataview_deferred_selection_guard.cpp
               ../gui/trusstable/truss_table_edit_service.cpp
               ../gui/resource_reference_sync.cpp
               ../core/filesystem_path_utils.cpp
               ../core/scene_grouping.cpp
               ../core/scene_node_operations.cpp
               ../core/units/units.cpp
               ../models/mvrscene.cpp)
target_include_directories(truss_table_edit_service_test PRIVATE
                           ../gui ../core ../models)
target_link_libraries(truss_table_edit_service_test PRIVATE
                      ${wxWidgets_LIBRARIES})
add_test(NAME TrussTableEditService COMMAND truss_table_edit_service_test)
set_tests_properties(TrussTableEditService PROPERTIES SKIP_RETURN_CODE 77)

add_executable(support_table_edit_service_test
               support_table_edit_service_test.cpp
               ../gui/supporttable/support_table_edit_service.cpp
               ../core/scene_grouping.cpp
               ../core/scene_node_operations.cpp
               ../core/units/units.cpp
               ../models/mvrscene.cpp)
target_include_directories(support_table_edit_service_test PRIVATE
                           ../gui ../core ../models)
target_link_libraries(support_table_edit_service_test PRIVATE
                      ${wxWidgets_LIBRARIES})
add_test(NAME SupportTableEditService COMMAND support_table_edit_service_test)
set_tests_properties(SupportTableEditService PROPERTIES SKIP_RETURN_CODE 77)

add_executable(mainwindow_cli_shortcut_router_test
               mainwindow_cli_shortcut_router_test.cpp
               ../gui/mainwindow_cli_shortcut_router.cpp
               ../gui/shortcut_registry.cpp)
target_include_directories(mainwindow_cli_shortcut_router_test PRIVATE ../gui)
add_test(NAME MainWindowCliShortcutRouter COMMAND mainwindow_cli_shortcut_router_test)

add_executable(console_command_parser_test console_command_parser_test.cpp)
target_link_libraries(console_command_parser_test PRIVATE
                      perastage_command_text_parser)
add_test(NAME ConsoleCommandParser COMMAND console_command_parser_test)

add_executable(editable_focus_utils_test
               editable_focus_utils_test.cpp
               ../gui/editable_focus_utils.cpp)
target_include_directories(editable_focus_utils_test PRIVATE ../gui)
target_link_libraries(editable_focus_utils_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME EditableFocusUtils COMMAND editable_focus_utils_test)
set_tests_properties(EditableFocusUtils PROPERTIES SKIP_RETURN_CODE 77)

add_executable(shortcut_registry_test
               shortcut_registry_test.cpp
               ../gui/shortcut_registry.cpp)
target_include_directories(shortcut_registry_test PRIVATE ../gui)
add_test(NAME ShortcutRegistry COMMAND shortcut_registry_test)


add_executable(ui_unit_utils_test
               ui_unit_utils_test.cpp
               ../core/units/units.cpp
               ../core/units/unit_label_utils.cpp)
target_include_directories(ui_unit_utils_test PRIVATE ../core)
add_test(NAME UiUnitUtilsRoundTrip COMMAND ui_unit_utils_test)

add_executable(gdtf_canonicalizer_test
               gdtf_canonicalizer_test.cpp
               build_info_stub.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp)
target_include_directories(gdtf_canonicalizer_test PRIVATE ../core ../third_party)
target_link_libraries(gdtf_canonicalizer_test PRIVATE
                      perastage_inspection_validation perastage_uuid
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME GdtfCanonicalizerExportRules COMMAND gdtf_canonicalizer_test)


add_executable(gdtf_source_fingerprint_test
               gdtf_source_fingerprint_test.cpp
               ../gui/gdtf_source_fingerprint.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(gdtf_source_fingerprint_test PRIVATE ../gui ../core)
add_test(NAME GdtfSourceFingerprint COMMAND gdtf_source_fingerprint_test)

add_executable(gdtf_metadata_summary_test
               gdtf_metadata_summary_test.cpp
               ../core/gdtf_metadata_summary.cpp)
target_include_directories(gdtf_metadata_summary_test PRIVATE ../core)
target_link_libraries(gdtf_metadata_summary_test PRIVATE
                      perastage_archive_zip_directory perastage_gdtf_read ${wxWidgets_LIBRARIES}
                      tinyxml2::tinyxml2)
add_test(NAME GdtfMetadataSummary COMMAND gdtf_metadata_summary_test)

add_executable(gdtf_read_services_test
               gdtf_read_services_test.cpp
               ../core/gdtf_metadata_summary.cpp
               ../mvr/gdtf_catalog_matcher.cpp
    ../mvr/gdtf_candidate_ranking.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(gdtf_read_services_test PRIVATE ../core ../mvr)
target_link_libraries(gdtf_read_services_test PRIVATE
                      perastage_archive_zip_directory perastage_gdtf_read ${wxWidgets_LIBRARIES}
                      tinyxml2::tinyxml2)
add_test(NAME GdtfReadServices COMMAND gdtf_read_services_test)
set_perastage_test_labels(GdtfReadServices LAYER tolerant-recovery DOMAINS gdtf zip)

add_executable(gdtf_inspection_test
               gdtf_inspection_test.cpp)
target_include_directories(gdtf_inspection_test PRIVATE ../core)
target_link_libraries(gdtf_inspection_test PRIVATE
                      perastage_inspection_gdtf ${wxWidgets_LIBRARIES})
add_test(NAME GdtfInspection COMMAND gdtf_inspection_test)
set_perastage_test_labels(GdtfInspection LAYER standard-strict
                          DOMAINS gdtf inspection zip core resources)

add_executable(gdtf_test_fixture_builder_test
               gdtf_test_fixture_builder_test.cpp
               support/gdtf_test_fixture_builder.cpp)
target_include_directories(gdtf_test_fixture_builder_test PRIVATE .)
target_link_libraries(gdtf_test_fixture_builder_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME GdtfTestFixtureBuilder COMMAND gdtf_test_fixture_builder_test)

add_test(NAME DummyGdtfFallbackArchiveStructure
         COMMAND "${Python3_EXECUTABLE}"
                 ${CMAKE_CURRENT_SOURCE_DIR}/check_dummy_gdtf_fallback.py
                 "${CMAKE_BINARY_DIR}/generated/library/fixtures/Dummy 1ch.gdtf")
set_tests_properties(DummyGdtfFallbackArchiveStructure PROPERTIES
                     REQUIRED_FILES "${CMAKE_BINARY_DIR}/generated/library/fixtures/Dummy 1ch.gdtf")
set_perastage_test_labels(DummyGdtfFallbackArchiveStructure LAYER standard-strict DOMAINS gdtf zip)

add_executable(dummy_gdtf_fallback_integration_test
               dummy_gdtf_fallback_integration_test.cpp
               build_info_stub.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               ../core/wx_path_utils.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(dummy_gdtf_fallback_integration_test PRIVATE ../core)
target_link_libraries(dummy_gdtf_fallback_integration_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_dependencies(dummy_gdtf_fallback_integration_test perastage_generated_dummy_gdtf)
add_test(NAME DummyGdtfFallbackIntegration
         COMMAND dummy_gdtf_fallback_integration_test
                 "${CMAKE_BINARY_DIR}/generated/library/fixtures/Dummy 1ch.gdtf")
set_tests_properties(DummyGdtfFallbackIntegration PROPERTIES
                     REQUIRED_FILES "${CMAKE_BINARY_DIR}/generated/library/fixtures/Dummy 1ch.gdtf")
set_perastage_test_labels(DummyGdtfFallbackIntegration LAYER perastage-extension DOMAINS gdtf export)
set_perastage_test_labels(GdtfTestFixtureBuilder LAYER standard-strict DOMAINS gdtf zip)
add_executable(gdtf_mode_channel_browser_test
               gdtf_mode_channel_browser_test.cpp
               ../core/gdtf/gdtf_mode_channel_browser.cpp
               ../core/gdtf/gdtf_channel_footprint.cpp)
target_include_directories(gdtf_mode_channel_browser_test PRIVATE ../core)
target_link_libraries(gdtf_mode_channel_browser_test PRIVATE tinyxml2::tinyxml2)
add_test(NAME GdtfModeChannelBrowser COMMAND gdtf_mode_channel_browser_test)

add_executable(gdtf_mode_browser_presenter_test
               gdtf_mode_browser_presenter_test.cpp
               ../gui/gdtf/gdtf_mode_browser_presenter.cpp
               ../core/gdtf/gdtf_mode_channel_browser.cpp
               ../core/gdtf/gdtf_channel_footprint.cpp)
target_include_directories(gdtf_mode_browser_presenter_test PRIVATE ../core ../gui)
target_link_libraries(gdtf_mode_browser_presenter_test PRIVATE tinyxml2::tinyxml2)
add_test(NAME GdtfModeBrowserPresenter COMMAND gdtf_mode_browser_presenter_test)

add_executable(gdtf_wheel_attribute_inspector_test
               gdtf_wheel_attribute_inspector_test.cpp
               ../core/gdtf/gdtf_color_cie.cpp
               ../core/gdtf/gdtf_wheel_catalog.cpp
               ../core/gdtf/gdtf_dmx_inspector.cpp
               ../core/gdtf/gdtf_mode_channel_browser.cpp
               ../core/gdtf/gdtf_channel_footprint.cpp)
target_include_directories(gdtf_wheel_attribute_inspector_test PRIVATE ../core)
target_link_libraries(gdtf_wheel_attribute_inspector_test PRIVATE tinyxml2::tinyxml2)
add_test(NAME GdtfWheelAttributeInspector COMMAND gdtf_wheel_attribute_inspector_test)



add_executable(gdtf_fixture_insertion_preparation_test
               gdtf_fixture_insertion_preparation_test.cpp
               ../core/gdtf_fixture_insertion_preparation.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(gdtf_fixture_insertion_preparation_test PRIVATE ../core)
target_link_libraries(gdtf_fixture_insertion_preparation_test PRIVATE
                      perastage_archive_zip_directory perastage_gdtf_read ${wxWidgets_LIBRARIES}
                      tinyxml2::tinyxml2)
add_test(NAME GdtfFixtureInsertionPreparation
         COMMAND gdtf_fixture_insertion_preparation_test)


add_executable(project_fixture_gdtf_apply_adapter_test
               project_fixture_gdtf_apply_adapter_test.cpp
               ../core/gdtf/editor/project_fixture_gdtf_apply_adapter.cpp
               ../core/gdtf/editor/gdtf_editor_context.cpp
               ../core/gdtf/editor/gdtf_editable_values.cpp
               ../core/gdtf/editor/gdtf_field_registry.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(project_fixture_gdtf_apply_adapter_test PRIVATE ../core ../models)
add_test(NAME ProjectFixtureGdtfApplyAdapter COMMAND project_fixture_gdtf_apply_adapter_test)
add_bash_policy_test(GdtfEditorCheckpoint08BFixtureApplyAdapter ${CMAKE_SOURCE_DIR}/tests/check_gdtf_editor_checkpoint08b_fixture_apply_adapter.sh)
set_tests_properties(GdtfEditorCheckpoint08BFixtureApplyAdapter PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
add_executable(project_truss_gdtf_apply_adapter_test
               project_truss_gdtf_apply_adapter_test.cpp
               ../core/gdtf/editor/project_truss_gdtf_apply_adapter.cpp
               ../core/gdtf/editor/gdtf_editor_context.cpp
               ../core/gdtf/editor/gdtf_editable_values.cpp
               ../core/gdtf/editor/gdtf_field_registry.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(project_truss_gdtf_apply_adapter_test PRIVATE ../core ../models)
add_test(NAME ProjectTrussGdtfApplyAdapter COMMAND project_truss_gdtf_apply_adapter_test)
add_bash_policy_test(GdtfEditorCheckpoint08CTrussApplyAdapter ${CMAKE_SOURCE_DIR}/tests/check_gdtf_editor_checkpoint08c_truss_apply_adapter.sh)
set_tests_properties(GdtfEditorCheckpoint08CTrussApplyAdapter PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
add_bash_policy_test(GdtfEditorCheckpoint08DStabilization ${CMAKE_SOURCE_DIR}/tests/check_gdtf_editor_checkpoint08d_stabilization.sh)
set_tests_properties(GdtfEditorCheckpoint08DStabilization PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_executable(gdtf_editor_context_test
               gdtf_editor_context_test.cpp
               ../core/gdtf/editor/gdtf_edit_session.cpp
               ../core/gdtf/editor/gdtf_editable_values.cpp
               ../core/gdtf/editor/gdtf_editor_context.cpp
               ../core/gdtf/editor/gdtf_field_registry.cpp
               ../core/gdtf/editor/project_fixture_gdtf_context.cpp
               ../core/gdtf/editor/project_truss_gdtf_context.cpp
               ../core/gdtf/editor/standalone_gdtf_context.cpp)
target_include_directories(gdtf_editor_context_test PRIVATE ../core)
target_link_libraries(gdtf_editor_context_test PRIVATE
                      perastage_archive_zip_directory perastage_gdtf_read ${wxWidgets_LIBRARIES}
                      tinyxml2::tinyxml2)
add_test(NAME GdtfEditorContext COMMAND gdtf_editor_context_test)

add_executable(gdtf_fixture_category_test
               gdtf_fixture_category_test.cpp
               support/gdtf_test_fixture_builder.cpp
               ../core/gdtf_fixture_category.cpp)
target_include_directories(gdtf_fixture_category_test PRIVATE support ../core)
target_link_libraries(gdtf_fixture_category_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME GdtfFixtureCategoryFallback COMMAND gdtf_fixture_category_test)

add_executable(gdtf_dictionary_color_roundtrip_test
               gdtf_dictionary_color_roundtrip_test.cpp
               support/gdtf_test_fixture_builder.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/gdtfdictionary.cpp
               ../core/layouts/LayoutManager.cpp
               ../core/layouts/LayoutImageResourceRegistry.cpp
               ../core/layouts/LayoutDefaultsLoader.cpp
               ../core/layouts/LayoutCollection.cpp
               ../core/layouts/LayoutTemplatePackageService.cpp
               ../core/layouts/LayoutTemplateSerializer.cpp
               ../core/projectutils.cpp
               ../core/runtime_storage.cpp
               ../core/library/library_bootstrap.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               mvr_io_stubs.cpp)
target_include_directories(gdtf_dictionary_color_roundtrip_test PRIVATE
                           . ../core ../third_party)
target_link_libraries(gdtf_dictionary_color_roundtrip_test PRIVATE
                      ${wxWidgets_LIBRARIES}
                      tinyxml2::tinyxml2)
add_test(NAME GdtfDictionaryColorRoundtrip COMMAND gdtf_dictionary_color_roundtrip_test)
set_perastage_test_labels(GdtfDictionaryColorRoundtrip LAYER perastage-extension DOMAINS gdtf project)

add_executable(gdtf_dictionary_color_mode_propagation_test
               gdtf_dictionary_color_mode_propagation_test.cpp
               support/gdtf_test_fixture_builder.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/gdtfdictionary.cpp
               ../core/layouts/LayoutManager.cpp
               ../core/layouts/LayoutImageResourceRegistry.cpp
               ../core/layouts/LayoutDefaultsLoader.cpp
               ../core/layouts/LayoutCollection.cpp
               ../core/layouts/LayoutTemplatePackageService.cpp
               ../core/layouts/LayoutTemplateSerializer.cpp
               ../core/projectutils.cpp
               ../core/runtime_storage.cpp
               ../core/library/library_bootstrap.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               mvr_io_stubs.cpp)
target_include_directories(gdtf_dictionary_color_mode_propagation_test PRIVATE
                           . ../core ../third_party)
target_link_libraries(gdtf_dictionary_color_mode_propagation_test PRIVATE
                      ${wxWidgets_LIBRARIES}
                      tinyxml2::tinyxml2)
add_test(NAME GdtfDictionaryColorModePropagation
         COMMAND gdtf_dictionary_color_mode_propagation_test)
set_perastage_test_labels(GdtfDictionaryColorModePropagation LAYER perastage-extension DOMAINS gdtf project)

add_executable(dictionary_seed_merge_backup_test
               dictionary_seed_merge_backup_test.cpp
               mvr_io_stubs.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/projectutils.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/layouts/LayoutManager.cpp
               ../core/layouts/LayoutImageResourceRegistry.cpp
               ../core/layouts/LayoutDefaultsLoader.cpp
               ../core/layouts/LayoutCollection.cpp
               ../core/layouts/LayoutTemplatePackageService.cpp
               ../core/layouts/LayoutTemplateSerializer.cpp
               ../core/filesystem_path_utils.cpp
               ../core/logger.cpp
               ../core/runtime_storage.cpp
               ../core/trussdictionary.cpp
               ../models/truss.cpp
               ../models/mvrscene.cpp)
target_include_directories(dictionary_seed_merge_backup_test PRIVATE
                           . ../core ../models ../third_party)
target_link_libraries(dictionary_seed_merge_backup_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME DictionarySeedMergeBackup COMMAND dictionary_seed_merge_backup_test)

add_executable(active_dictionary_workflow_test
               active_dictionary_workflow_test.cpp
               mvr_io_stubs.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/projectutils.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/dictionary_bundle.cpp
               ../core/layouts/LayoutManager.cpp
               ../core/layouts/LayoutImageResourceRegistry.cpp
               ../core/layouts/LayoutDefaultsLoader.cpp
               ../core/layouts/LayoutCollection.cpp
               ../core/layouts/LayoutTemplatePackageService.cpp
               ../core/layouts/LayoutTemplateSerializer.cpp
               ../core/filesystem_path_utils.cpp
               ../core/logger.cpp
               ../core/runtime_storage.cpp
               ../core/trussdictionary.cpp
               ../models/truss.cpp
               ../models/mvrscene.cpp)
target_include_directories(active_dictionary_workflow_test PRIVATE
                           . ../core ../models ../third_party)
target_link_libraries(active_dictionary_workflow_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME ActiveDictionaryWorkflow COMMAND active_dictionary_workflow_test)
add_test(NAME DictionaryArchiveSafety COMMAND active_dictionary_workflow_test --archive-only)

add_executable(layout_template_serializer_test
               layout_template_serializer_test.cpp layout_physical_viewport_model_test.cpp
               ../core/layouts/LayoutTemplateSerializer.cpp)
add_test(NAME LayoutTemplateSerializer COMMAND layout_template_serializer_test)



add_executable(layout_selection_policy_test
               layout_selection_policy_test.cpp
               ../core/layouts/LayoutSelectionPolicy.cpp)
target_include_directories(layout_selection_policy_test PRIVATE
                           ../core/layouts)
add_test(NAME LayoutSelectionPolicy
         COMMAND layout_selection_policy_test)

add_executable(layout_template_package_service_test
               layout_template_package_service_test.cpp
               ../core/layouts/LayoutCollection.cpp
               ../core/layouts/LayoutTemplatePackageService.cpp
               ../core/layouts/LayoutTemplateSerializer.cpp
               ../core/layouts/LayoutImageResourceRegistry.cpp
               ../core/runtime_storage.cpp
               ../core/filesystem_path_utils.cpp
               ../core/projectutils.cpp
               ../core/library/library_bootstrap.cpp
               ../core/logger.cpp)
target_include_directories(layout_template_package_service_test PRIVATE
                           . ../core ../core/layouts ../third_party)
target_link_libraries(layout_template_package_service_test PRIVATE
                      ${wxWidgets_LIBRARIES})
add_test(NAME LayoutTemplatePackageService
         COMMAND layout_template_package_service_test)

add_executable(layout_collection_zorder_test
               layout_collection_zorder_test.cpp
               ../core/layouts/LayoutCollection.cpp)
add_test(NAME LayoutCollectionZOrder COMMAND layout_collection_zorder_test)

add_executable(layout_template_import_name_collision_test
               layout_template_import_name_collision_test.cpp
               configmanager_layoutmanager_stub.cpp
               ../core/layouts/LayoutManager.cpp
    ../core/layouts/LayoutImageResourceRegistry.cpp
               ../core/layouts/LayoutDefaultsLoader.cpp
               ../core/projectutils.cpp
               ../core/logger.cpp
               ../core/library/library_bootstrap.cpp
               ../core/layouts/LayoutCollection.cpp
               ../core/layouts/LayoutTemplateSerializer.cpp
    ../core/layouts/LayoutTemplatePackageService.cpp
    ../core/layouts/LayoutSelectionPolicy.cpp
    ../core/runtime_storage.cpp
    ../core/filesystem_path_utils.cpp)
target_link_libraries(layout_template_import_name_collision_test
                      PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME LayoutTemplateImportNameCollision
         COMMAND layout_template_import_name_collision_test)

add_executable(layout_defaults_load_from_empty_config_test
               layout_defaults_load_from_empty_config_test.cpp
               configmanager_layoutmanager_stub.cpp
               ../core/layouts/LayoutManager.cpp
    ../core/layouts/LayoutImageResourceRegistry.cpp
               ../core/layouts/LayoutDefaultsLoader.cpp
               ../core/projectutils.cpp
               ../core/logger.cpp
               ../core/library/library_bootstrap.cpp
               ../core/layouts/LayoutCollection.cpp
               ../core/layouts/LayoutTemplateSerializer.cpp
    ../core/layouts/LayoutTemplatePackageService.cpp
    ../core/layouts/LayoutSelectionPolicy.cpp
    ../core/runtime_storage.cpp
    ../core/filesystem_path_utils.cpp)
target_link_libraries(layout_defaults_load_from_empty_config_test
                      PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME LayoutDefaultsLoadFromEmptyConfig
         COMMAND layout_defaults_load_from_empty_config_test)

set(PERASTAGE_TEST_LIBRARY_PATH "${CMAKE_CURRENT_BINARY_DIR}/runtime-library")
file(REMOVE_RECURSE "${PERASTAGE_TEST_LIBRARY_PATH}")
file(COPY "${CMAKE_SOURCE_DIR}/library/" DESTINATION "${PERASTAGE_TEST_LIBRARY_PATH}")

function(set_library_env TEST_NAME)
    set_tests_properties(${TEST_NAME} PROPERTIES
        ENVIRONMENT "PERASTAGE_LIBRARY_PATH=${PERASTAGE_TEST_LIBRARY_PATH}")
endfunction()

set(LAYOUT_SOURCES
    ../core/layouts/LayoutManager.cpp
    ../core/layouts/LayoutImageResourceRegistry.cpp
    ../core/layouts/LayoutDefaultsLoader.cpp
    ../core/layouts/LayoutCollection.cpp
    ../core/layouts/LayoutTemplateSerializer.cpp
    ../core/layouts/LayoutTemplatePackageService.cpp
    ../core/layouts/LayoutSelectionPolicy.cpp
    ../core/runtime_storage.cpp
    ../core/filesystem_path_utils.cpp)

if(TARGET podofo::podofo)
    add_executable(pdf_text_test pdf_text_test.cpp ../core/pdftext.cpp)
    target_link_libraries(pdf_text_test PRIVATE podofo::podofo ${wxWidgets_LIBRARIES})
    target_include_directories(pdf_text_test PRIVATE ../core)
    target_include_directories(pdf_text_test PRIVATE .)
    add_test(NAME PdfTextComparison COMMAND pdf_text_test ${CMAKE_CURRENT_SOURCE_DIR}/data)
    set_library_env(PdfTextComparison)
endif()

add_executable(autopatcher_test autopatcher_test.cpp
               ../core/autopatcher.cpp ../core/autopatcher_defaults.cpp
               ../core/patchmanager.cpp)
target_include_directories(autopatcher_test PRIVATE ../core ../models ../viewer3d)
add_test(NAME AutoPatchTypeGrouping COMMAND autopatcher_test)
set_library_env(AutoPatchTypeGrouping)

add_executable(autopatcher_grouping_test autopatcher_grouping_test.cpp
               ../core/autopatcher.cpp ../core/autopatcher_defaults.cpp
               ../core/patchmanager.cpp)
target_include_directories(autopatcher_grouping_test PRIVATE ../core ../models ../viewer3d)
add_test(NAME AutoPatchGroupIntegrity COMMAND autopatcher_grouping_test)
set_library_env(AutoPatchGroupIntegrity)

add_executable(autopatcher_universe_wrap_test autopatcher_universe_wrap_test.cpp
               ../core/autopatcher.cpp ../core/autopatcher_defaults.cpp
               ../core/patchmanager.cpp)
target_include_directories(autopatcher_universe_wrap_test PRIVATE ../core ../models ../viewer3d)
add_test(NAME AutoPatchUniverseWrap COMMAND autopatcher_universe_wrap_test)
set_library_env(AutoPatchUniverseWrap)

add_executable(autopatcher_topology_test autopatcher_topology_test.cpp
               ../core/autopatcher.cpp ../core/autopatcher_defaults.cpp
               ../core/patchmanager.cpp)
target_include_directories(autopatcher_topology_test PRIVATE ../core ../models ../viewer3d)
add_test(NAME AutoPatchTopology COMMAND autopatcher_topology_test)
set_library_env(AutoPatchTopology)

# Compile shared MVR round-trip implementations once per include context.
set(PERASTAGE_TEST_MVR_ROUNDTRIP_SOURCES
    ../core/configmanager.cpp
    ../core/dummyprofilelibrary.cpp
    ../core/fixture_visual_color.cpp
    ../core/gdtf_fixture_category.cpp
    ../core/layer_service.cpp
    ../core/mvr_identity_recovery.cpp
    ../core/projectutils.cpp
    ../core/runtime_storage.cpp
    ../core/scene_grouping.cpp
    ../core/scene_node_operations.cpp
    ../core/scene_transform_integrity.cpp
    ../core/utf8_utils.cpp
    ../core/wx_path_utils.cpp
    ../models/fixture.cpp
    ../models/layer.cpp
    ../models/mvrscene.cpp
    ../models/sceneobject.cpp
    ../models/truss.cpp
    ../mvr/mvr_export_archive_writer.cpp
    ../mvr/mvr_export_gdtf_resources.cpp
    ../mvr/mvr_export_preparation.cpp
    ../mvr/mvr_export_resource_collection.cpp
    ../mvr/mvr_export_transport.cpp
    ../mvr/mvr_import_project_application.cpp
    ../mvr/mvr_xml_document_writer.cpp
    ../mvr/mvr_xml_extension_writer.cpp
    ../mvr/mvr_xml_scene_object_writer.cpp
    ../mvr/mvrexporter.cpp ../mvr/mvrexporter_application.cpp
    ../mvr/mvrimporter.cpp
    ../mvr/primitive_model_resources.cpp
    ../viewer2d/fixture_label_overrides.cpp
    ${PERASTAGE_TEST_MVR_CATALOG_SOURCES}
    ${LAYOUT_SOURCES})
add_library(perastage_test_mvr_roundtrip_objects OBJECT
            ${PERASTAGE_TEST_MVR_ROUNDTRIP_SOURCES})
target_include_directories(perastage_test_mvr_roundtrip_objects PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party
                           ${CMAKE_SOURCE_DIR}/core ${CMAKE_SOURCE_DIR}/mvr
                           ${CMAKE_SOURCE_DIR}/models
                           ${CMAKE_SOURCE_DIR}/core/diagnostics)
target_link_libraries(perastage_test_mvr_roundtrip_objects PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
set(PERASTAGE_TEST_MVR_ROUNDTRIP_OBJECTS
    $<TARGET_OBJECTS:perastage_test_mvr_roundtrip_objects>)

add_library(perastage_test_mvr_roundtrip_support_objects OBJECT
            ${PERASTAGE_TEST_MVR_ROUNDTRIP_SOURCES})
target_include_directories(perastage_test_mvr_roundtrip_support_objects PRIVATE
                           . support ../core ../models ../mvr ../gui ../third_party
                           ${CMAKE_SOURCE_DIR}/core ${CMAKE_SOURCE_DIR}/mvr
                           ${CMAKE_SOURCE_DIR}/models
                           ${CMAKE_SOURCE_DIR}/core/diagnostics)
target_link_libraries(perastage_test_mvr_roundtrip_support_objects PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
set(PERASTAGE_TEST_MVR_ROUNDTRIP_SUPPORT_OBJECTS
    $<TARGET_OBJECTS:perastage_test_mvr_roundtrip_support_objects>)

add_executable(save_load_roundtrip_test save_load_roundtrip_test.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_SUPPORT_OBJECTS})
target_include_directories(save_load_roundtrip_test PRIVATE
                           . support ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(save_load_roundtrip_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME SaveLoadRoundtrip COMMAND save_load_roundtrip_test)
set_library_env(SaveLoadRoundtrip)

add_executable(mvr_identifier_integrity_test mvr_identifier_integrity_test.cpp
               ../core/scene_clipboard.cpp
               ../mvr/mvrscenemerger.cpp
               ../mvr/mvr_merge_analyzer.cpp
               ../mvr/mvr_merge_applier.cpp
               ../mvr/mvr_merge_resource_rewriter.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_SUPPORT_OBJECTS})
target_include_directories(mvr_identifier_integrity_test PRIVATE
                           . support ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_identifier_integrity_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_mvr_read perastage_mvr_import_application_read
                      perastage_inspection_validation)
add_test(NAME MvrIdentifierIntegrity COMMAND mvr_identifier_integrity_test)
set_library_env(MvrIdentifierIntegrity)

set_perastage_test_labels(MvrIdentifierIntegrity LAYER standard-strict DOMAINS mvr project zip)
add_bash_policy_test(TrussIdentifierReplacementBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_truss_identifier_replacement.sh LABELS "mvr;architecture")
if(Python3_Interpreter_FOUND)
    add_test(NAME MvrIdentifierIndependent
             COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/mvr_identifier_independent_test.py
                     $<TARGET_FILE:mvr_identifier_integrity_test>)
    set_library_env(MvrIdentifierIndependent)
    set_perastage_test_labels(MvrIdentifierIndependent LAYER standard-strict DOMAINS mvr project zip)
endif()


add_executable(mvr_fixture_addresses_test mvr_fixture_addresses_test.cpp
               mvr_fixture_network_cases.cpp
               mvr_support_address_cases.cpp
               mvr_truss_address_cases.cpp
               ../core/gdtf/editor/project_fixture_gdtf_apply_adapter.cpp
               ../gui/fixture_patch_workflow.cpp
               ../core/configmanager_scene_access.cpp
               ../core/scene_clipboard.cpp
               ../core/autopatcher.cpp ../core/autopatcher_defaults.cpp ../core/patchmanager.cpp
               ../mvr/mvrscenemerger.cpp
               ../mvr/mvr_merge_analyzer.cpp
               ../mvr/mvr_merge_applier.cpp
               ../mvr/mvr_merge_resource_rewriter.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_SUPPORT_OBJECTS})
target_include_directories(mvr_fixture_addresses_test PRIVATE
                           . support ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_fixture_addresses_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_mvr_read perastage_mvr_import_application_read
                      perastage_inspection_validation perastage_scene_organization)
add_test(NAME MvrFixtureAddresses COMMAND mvr_fixture_addresses_test)
set_library_env(MvrFixtureAddresses)

set_perastage_test_labels(MvrFixtureAddresses LAYER standard-strict DOMAINS mvr project zip)
add_test(NAME MvrFixtureAddressesIndependent
         COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/mvr_fixture_addresses_independent_test.py
                 $<TARGET_FILE:mvr_fixture_addresses_test>)
set_library_env(MvrFixtureAddressesIndependent)
set_perastage_test_labels(MvrFixtureAddressesIndependent LAYER standard-strict DOMAINS mvr project zip)

add_executable(mvr_layer_matrix_test mvr_layer_matrix_test.cpp
               ../mvr/mvrscenemerger.cpp
               ../mvr/mvr_merge_analyzer.cpp
               ../mvr/mvr_merge_applier.cpp
               ../mvr/mvr_merge_resource_rewriter.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_SUPPORT_OBJECTS})
target_include_directories(mvr_layer_matrix_test PRIVATE
                           . support ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_layer_matrix_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_mvr_read perastage_mvr_import_application_read
                      perastage_inspection_validation)
add_test(NAME MvrLayerMatrix COMMAND mvr_layer_matrix_test)
set_library_env(MvrLayerMatrix)

set_perastage_test_labels(MvrLayerMatrix LAYER standard-strict DOMAINS mvr project zip)
add_test(NAME MvrLayerMatrixIndependent
         COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/mvr_layer_matrix_independent_test.py
                 $<TARGET_FILE:mvr_layer_matrix_test>)
set_library_env(MvrLayerMatrixIndependent)
set_perastage_test_labels(MvrLayerMatrixIndependent LAYER standard-strict DOMAINS mvr project zip)

add_executable(mvr_symdef_integrity_test mvr_symdef_integrity_test.cpp
               mvr_matrix_precision_regression.cpp
               ../core/scene_clipboard.cpp
               ../mvr/mvrscenemerger.cpp
               ../mvr/mvr_merge_analyzer.cpp
               ../mvr/mvr_merge_applier.cpp
               ../mvr/mvr_merge_resource_rewriter.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_SUPPORT_OBJECTS})
target_include_directories(mvr_symdef_integrity_test PRIVATE
                           . support ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_symdef_integrity_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_mvr_read perastage_mvr_import_application_read
                      perastage_inspection_validation)
add_test(NAME MvrSymdefIntegrity COMMAND mvr_symdef_integrity_test)
set_library_env(MvrSymdefIntegrity)

set_perastage_test_labels(MvrSymdefIntegrity LAYER standard-strict DOMAINS mvr project zip)
if(Python3_Interpreter_FOUND)
    add_test(NAME MvrSymdefIndependent
             COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/mvr_symdef_independent_test.py
                     $<TARGET_FILE:mvr_symdef_integrity_test>)
    set_library_env(MvrSymdefIndependent)
    set_perastage_test_labels(MvrSymdefIndependent LAYER standard-strict DOMAINS mvr project zip)
endif()


add_executable(mvr_class_integrity_test mvr_class_integrity_test.cpp
               ../core/scene_clipboard.cpp
               ../core/rigging_extra_weight_settings.cpp
               ../mvr/mvrscenemerger.cpp
               ../mvr/mvr_merge_analyzer.cpp
               ../mvr/mvr_merge_applier.cpp
               ../mvr/mvr_merge_resource_rewriter.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_SUPPORT_OBJECTS})
target_include_directories(mvr_class_integrity_test PRIVATE
                           . support ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_class_integrity_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_mvr_read perastage_mvr_import_application_read
                      perastage_inspection_validation perastage_scene_organization)
add_test(NAME MvrClassIntegrity COMMAND mvr_class_integrity_test)
set_library_env(MvrClassIntegrity)

set_perastage_test_labels(MvrClassIntegrity LAYER standard-strict DOMAINS mvr project zip)
if(Python3_Interpreter_FOUND)
    add_test(NAME MvrClassIndependent
             COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/mvr_class_independent_test.py
                     $<TARGET_FILE:mvr_class_integrity_test>)
    set_library_env(MvrClassIndependent)
    set_perastage_test_labels(MvrClassIndependent LAYER standard-strict DOMAINS mvr project zip)
endif()

add_executable(mvr_focus_integrity_test mvr_focus_integrity_test.cpp
               mvr_screen_roundtrip.cpp
               mvr_legacy_screen.cpp
               ../core/scene_clipboard.cpp
               ../mvr/mvrscenemerger.cpp
               ../mvr/mvr_merge_analyzer.cpp
               ../mvr/mvr_merge_applier.cpp
               ../mvr/mvr_merge_resource_rewriter.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_SUPPORT_OBJECTS})
target_include_directories(mvr_focus_integrity_test PRIVATE
                           . support ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_focus_integrity_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_mvr_read perastage_mvr_import_application_read
                      perastage_inspection_validation)
add_test(NAME MvrFocusIntegrity COMMAND mvr_focus_integrity_test)
set_library_env(MvrFocusIntegrity)
target_link_libraries(mvr_focus_integrity_test PRIVATE perastage_scene_organization)

set_perastage_test_labels(MvrFocusIntegrity LAYER standard-strict DOMAINS mvr project zip)
if(Python3_Interpreter_FOUND)
    add_test(NAME MvrFocusIndependent
             COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/mvr_focus_independent_test.py
                     $<TARGET_FILE:mvr_focus_integrity_test>)
    set_library_env(MvrFocusIndependent)
    set_perastage_test_labels(MvrFocusIndependent LAYER standard-strict DOMAINS mvr project zip)
endif()

set(standalone_definition_sources
    ../core/gdtf/editor/basic_definition.cpp
    ../core/gdtf/editor/standalone_save.cpp
    ../core/gdtf/editor/standalone_gdtf_context.cpp
    ../core/gdtf/editor/gdtf_edit_session.cpp
    ../core/gdtf/editor/gdtf_editable_values.cpp
    ../core/gdtf/editor/gdtf_editor_context.cpp
    ../core/gdtf/editor/gdtf_field_registry.cpp)
add_executable(mvr_project_fixture_metadata_contracts_test
               ${standalone_definition_sources}
               ../core/gdtf_document_mutation.cpp
               mvr_project_fixture_metadata_contracts_test.cpp
               ../gui/inspector_project_source.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/configmanager.cpp ../core/configservices.cpp
               ../core/projectutils.cpp ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp ../core/gdtf_fixture_category.cpp
               ../core/layer_service.cpp ../core/scene_grouping.cpp ../core/scene_node_operations.cpp
               ../core/utf8_utils.cpp ../core/trussdictionary.cpp
               ../core/trussloader.cpp ../core/wx_path_utils.cpp
               ../core/runtime_storage.cpp ../core/truss_gdtf_builder.cpp
               ../core/dummyprofilelibrary.cpp
               ../mvr/mvrimporter.cpp ../mvr/mvr_import_project_application.cpp


               ../core/fixture_visual_color.cpp ${PERASTAGE_TEST_MVR_CATALOG_SOURCES}
               ../viewer2d/fixture_label_overrides.cpp ../mvr/mvrexporter.cpp ../mvr/mvrexporter_application.cpp ../mvr/mvr_export_archive_writer.cpp ../mvr/mvr_export_transport.cpp ../mvr/mvr_export_resource_collection.cpp ../mvr/mvr_export_gdtf_resources.cpp ../mvr/mvr_export_preparation.cpp
               ../mvr/mvr_xml_document_writer.cpp ../mvr/mvr_xml_scene_object_writer.cpp ../mvr/mvr_xml_extension_writer.cpp
               ../core/scene_transform_integrity.cpp
               ../core/mvr_identity_recovery.cpp
               ../mvr/primitive_model_resources.cpp
               ../core/gdtf_canonicalizer.cpp ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp gdtfloader_stub.cpp consolepanel_stub.cpp
               ../models/mvrscene.cpp ../models/fixture.cpp ../models/truss.cpp
               ../models/sceneobject.cpp ../models/layer.cpp ${LAYOUT_SOURCES})
target_include_directories(mvr_project_fixture_metadata_contracts_test PRIVATE "${CMAKE_BINARY_DIR}/core/generated"
                           . support ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_project_fixture_metadata_contracts_test PRIVATE perastage_inspection_gdtf
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_inspection_mvr)
add_test(NAME MvrProjectFixtureMetadataContracts
         COMMAND mvr_project_fixture_metadata_contracts_test)
set_perastage_test_labels(MvrProjectFixtureMetadataContracts
                          LAYER standard-strict DOMAINS mvr project gui inspection)
set_library_env(MvrProjectFixtureMetadataContracts)

add_executable(project_support_userdata_roundtrip_test project_support_userdata_roundtrip_test.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_OBJECTS})
target_include_directories(project_support_userdata_roundtrip_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(project_support_userdata_roundtrip_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME ProjectSupportUserDataRoundtrip COMMAND project_support_userdata_roundtrip_test)
set_library_env(ProjectSupportUserDataRoundtrip)

add_executable(project_preserved_fields_roundtrip_test project_preserved_fields_roundtrip_test.cpp
    mvr_symbol_collision_test.cpp
    support/gdtf_test_fixture_builder.cpp build_info_stub.cpp
    ../core/configservices.cpp ../core/library/library_bootstrap.cpp
    ../core/gdtfdictionary.cpp ../core/trussdictionary.cpp ../core/trussloader.cpp
    ../core/truss_gdtf_builder.cpp ../core/gdtf_canonicalizer.cpp
    ../core/gdtf_mutation_audit.cpp ../core/logger.cpp
    gdtfloader_stub.cpp consolepanel_stub.cpp
    support/mvr_structure_fixture.h
    ../mvr/mvr_merge_analyzer.cpp ../mvr/mvr_merge_applier.cpp ../mvr/mvr_merge_resource_rewriter.cpp
    ${PERASTAGE_TEST_MVR_ROUNDTRIP_OBJECTS})
target_include_directories(project_preserved_fields_roundtrip_test PRIVATE
    . ../core ../models ../mvr ../gui ../third_party ../viewer3d)
target_link_libraries(project_preserved_fields_roundtrip_test PRIVATE
    ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2 perastage_mvr_read
    perastage_mvr_import_application_read perastage_inspection_validation
    perastage_layer_validation)
target_sources(project_preserved_fields_roundtrip_test PRIVATE project_integrity_recovery_cases.cpp)
target_sources(project_preserved_fields_roundtrip_test PRIVATE
    project_scene_access_cases.cpp ../core/configmanager_scene_access.cpp
    ../gui/dimension_properties.cpp ../gui/fixturetable/fixture_table_parser.cpp ../core/units/units.cpp)
target_link_libraries(project_preserved_fields_roundtrip_test PRIVATE perastage_scene_organization perastage_dmx_patch)
add_test(NAME ProjectSceneAccess COMMAND project_preserved_fields_roundtrip_test --scene-access)
set_library_env(ProjectSceneAccess)
set_perastage_test_labels(ProjectSceneAccess LAYER standard-strict DOMAINS mvr project)
add_test(NAME ProjectIntegrityRecovery COMMAND project_preserved_fields_roundtrip_test --integrity-recovery)
set_library_env(ProjectIntegrityRecovery)
set_perastage_test_labels(ProjectIntegrityRecovery LAYER standard-strict DOMAINS mvr project)
add_test(NAME ProjectPreservedFieldsRoundtrip COMMAND project_preserved_fields_roundtrip_test)
add_test(NAME MvrSymbolCollisionLifecycle COMMAND project_preserved_fields_roundtrip_test --symbol-collisions)
add_test(NAME MvrSymbolInvalidIsolation COMMAND project_preserved_fields_roundtrip_test --symbol-invalid)
set_perastage_test_labels(MvrSymbolCollisionLifecycle
                         LAYER standard-strict DOMAINS mvr project)
set_perastage_test_labels(MvrSymbolInvalidIsolation
                         LAYER standard-strict DOMAINS mvr project)
add_test(NAME ProjectStructuredMvrRoundtrip COMMAND project_preserved_fields_roundtrip_test --structure)
add_bash_policy_test(MvrSourceStructureBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_mvr_source_structure_boundary.sh LABELS "mvr;architecture")
set_library_env(ProjectStructuredMvrRoundtrip)
add_test(NAME ProjectStructuredGeometryRoundtrip COMMAND project_preserved_fields_roundtrip_test --structure-geometry)
add_test(NAME ProjectStructuredDependenciesRoundtrip COMMAND project_preserved_fields_roundtrip_test --structure-dependencies)
add_test(NAME ProjectStructuredGeometryDependenciesRoundtrip COMMAND project_preserved_fields_roundtrip_test --structure-geometry-dependencies)
add_test(NAME ProjectStructuredMergeRoundtrip COMMAND project_preserved_fields_roundtrip_test --structure-merge)
add_test(NAME ProjectStructuredMergeDependenciesRoundtrip COMMAND project_preserved_fields_roundtrip_test --structure-merge-dependencies)
foreach(test_name IN ITEMS ProjectStructuredGeometryRoundtrip ProjectStructuredDependenciesRoundtrip ProjectStructuredGeometryDependenciesRoundtrip ProjectStructuredMergeRoundtrip ProjectStructuredMergeDependenciesRoundtrip)
    set_library_env(${test_name})
endforeach()
set_library_env(ProjectPreservedFieldsRoundtrip)

add_executable(truss_path_encoding_regression_test
               truss_path_encoding_regression_test.cpp
               build_info_stub.cpp
               configmanager_layoutmanager_stub.cpp
               ../core/projectutils.cpp
               ../core/apppaths.cpp
               ../core/filesystem_path_utils.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               ../core/runtime_storage.cpp
               ../core/library/library_bootstrap.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/wx_path_utils.cpp
               ../models/truss.cpp)
target_include_directories(truss_path_encoding_regression_test PRIVATE
                           . ../core ../models ../third_party)
target_link_libraries(truss_path_encoding_regression_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME TrussPathEncodingRegression COMMAND truss_path_encoding_regression_test)

add_executable(rider_fixture_resolution_test
               rider_fixture_resolution_test.cpp
               ../core/rider_fixture_resolution.cpp
               ../mvr/gdtf_catalog_matcher.cpp
    ../mvr/gdtf_candidate_ranking.cpp)
target_include_directories(rider_fixture_resolution_test PRIVATE
                           ../core ../mvr ../third_party)
add_test(NAME RiderFixtureResolution COMMAND rider_fixture_resolution_test)
add_bash_policy_test(RiderFixturePreflightWiring
                     ${CMAKE_CURRENT_SOURCE_DIR}/check_rider_fixture_preflight_wiring.sh)

add_executable(rider_truss_dictionary_normalization_test
               rider_truss_dictionary_normalization_test.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               pdftext_stub.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ../core/riderimporter.cpp
               ../core/native_pipe.cpp
               ../core/stock_run.cpp
               ../core/rider_text_semantics.cpp
               ../core/units/units.cpp
               ../core/hoist_weight_distribution.cpp
               ../core/autopatcher.cpp ../core/autopatcher_defaults.cpp
               ../core/patchmanager.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/projectutils.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/layer_service.cpp
               ../core/scene_grouping.cpp ../core/scene_node_operations.cpp
               ../core/utf8_utils.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/wx_path_utils.cpp
               ../core/runtime_storage.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/dummyprofilelibrary.cpp
               ../mvr/mvrimporter.cpp ../mvr/mvr_import_project_application.cpp


               ../core/fixture_visual_color.cpp
               ${PERASTAGE_TEST_MVR_CATALOG_SOURCES}
               ../viewer2d/fixture_label_overrides.cpp
               ../mvr/mvrexporter.cpp ../mvr/mvrexporter_application.cpp ../mvr/mvr_export_archive_writer.cpp ../mvr/mvr_export_transport.cpp ../mvr/mvr_export_resource_collection.cpp ../mvr/mvr_export_gdtf_resources.cpp ../mvr/mvr_export_preparation.cpp
               ../mvr/mvr_xml_document_writer.cpp ../mvr/mvr_xml_scene_object_writer.cpp ../mvr/mvr_xml_extension_writer.cpp
               ../core/scene_transform_integrity.cpp
               ../core/mvr_identity_recovery.cpp
               ../mvr/primitive_model_resources.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp
               ${LAYOUT_SOURCES})
target_include_directories(rider_truss_dictionary_normalization_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_truss_dictionary_normalization_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderTrussDictionaryNormalization COMMAND rider_truss_dictionary_normalization_test)

add_executable(mvr_gdtf_import_matching_test mvr_gdtf_import_matching_test.cpp
               ${PERASTAGE_TEST_MVR_CATALOG_SOURCES})
target_include_directories(mvr_gdtf_import_matching_test PRIVATE ../mvr ../third_party)
add_test(NAME MvrGdtfImportMatching COMMAND mvr_gdtf_import_matching_test)
set_perastage_test_labels(MvrGdtfImportMatching LAYER perastage-extension DOMAINS mvr gdtf)

add_executable(mvr_dmx_address_test mvr_dmx_address_test.cpp
               build_info_stub.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_OBJECTS})
target_include_directories(mvr_dmx_address_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_dmx_address_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME MvrDmxAddressConversion COMMAND mvr_dmx_address_test)
set_perastage_test_labels(MvrDmxAddressConversion LAYER perastage-extension DOMAINS mvr)
set_library_env(MvrDmxAddressConversion)


add_executable(mvr_support_userdata_roundtrip_test mvr_support_userdata_roundtrip_test.cpp
               support/mvr_userdata_test_utils.h
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_OBJECTS})
target_include_directories(mvr_support_userdata_roundtrip_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_support_userdata_roundtrip_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME MvrSupportUserDataRoundtrip COMMAND mvr_support_userdata_roundtrip_test)
set_perastage_test_labels(MvrSupportUserDataRoundtrip LAYER perastage-extension DOMAINS mvr project)
set_library_env(MvrSupportUserDataRoundtrip)

add_executable(mvr_perastage_metadata_recovery_test
               mvr_perastage_metadata_recovery_test.cpp
               ../core/truss_attachment_candidates.cpp

               build_info_stub.cpp
               ../core/configmanager.cpp ../core/configservices.cpp
               ../core/projectutils.cpp ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp ../core/gdtf_fixture_category.cpp
               ../core/layer_service.cpp ../core/scene_grouping.cpp ../core/scene_node_operations.cpp
               ../core/utf8_utils.cpp ../core/trussdictionary.cpp
               ../core/trussloader.cpp ../core/wx_path_utils.cpp
               ../core/runtime_storage.cpp ../core/truss_gdtf_builder.cpp
               ../core/dummyprofilelibrary.cpp
               ../mvr/mvrimporter.cpp ../mvr/mvr_import_project_application.cpp


               ../core/fixture_visual_color.cpp ${PERASTAGE_TEST_MVR_CATALOG_SOURCES}
               ../viewer2d/fixture_label_overrides.cpp
               ../mvr/mvrexporter.cpp ../mvr/mvrexporter_application.cpp ../mvr/mvr_export_archive_writer.cpp ../mvr/mvr_export_transport.cpp ../mvr/mvr_export_resource_collection.cpp ../mvr/mvr_export_gdtf_resources.cpp ../mvr/mvr_export_preparation.cpp
               ../mvr/mvr_xml_document_writer.cpp ../mvr/mvr_xml_scene_object_writer.cpp ../mvr/mvr_xml_extension_writer.cpp
               ../core/scene_transform_integrity.cpp
               ../core/mvr_identity_recovery.cpp
               ../mvr/primitive_model_resources.cpp
               ../core/gdtf_canonicalizer.cpp ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp gdtfloader_stub.cpp consolepanel_stub.cpp
               ../models/mvrscene.cpp ../models/fixture.cpp ../models/truss.cpp
               ../models/sceneobject.cpp ../models/layer.cpp ${LAYOUT_SOURCES})
target_include_directories(mvr_perastage_metadata_recovery_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_perastage_metadata_recovery_test PRIVATE
                      perastage_archive_zip_directory perastage_gdtf_read ${wxWidgets_LIBRARIES}
                      tinyxml2::tinyxml2)
add_test(NAME MvrPerastageMetadataRecovery
         COMMAND mvr_perastage_metadata_recovery_test)
set_perastage_test_labels(MvrPerastageMetadataRecovery
                          LAYER tolerant-recovery DOMAINS mvr zip)
set_library_env(MvrPerastageMetadataRecovery)

add_executable(fixture_visual_color_test fixture_visual_color_test.cpp
               ../core/fixture_visual_color.cpp)
target_include_directories(fixture_visual_color_test PRIVATE ../core)
add_test(NAME FixtureVisualColor COMMAND fixture_visual_color_test)


add_executable(mvr_layer_appearance_userdata_test mvr_layer_appearance_userdata_test.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_OBJECTS})
target_include_directories(mvr_layer_appearance_userdata_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_layer_appearance_userdata_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME MvrLayerAppearanceUserData COMMAND mvr_layer_appearance_userdata_test)
set_perastage_test_labels(MvrLayerAppearanceUserData LAYER perastage-extension DOMAINS mvr project)
set_library_env(MvrLayerAppearanceUserData)


add_executable(mvr_fixture_category_roundtrip_test mvr_fixture_category_roundtrip_test.cpp
               support/mvr_userdata_test_utils.h
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_SUPPORT_OBJECTS})
target_include_directories(mvr_fixture_category_roundtrip_test PRIVATE
                           . support ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_fixture_category_roundtrip_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME MvrFixtureCategoryRoundtrip COMMAND mvr_fixture_category_roundtrip_test)
set_perastage_test_labels(MvrFixtureCategoryRoundtrip LAYER perastage-extension DOMAINS mvr gdtf)
set_library_env(MvrFixtureCategoryRoundtrip)

add_executable(mvr_sceneobject_symbol_identity_test mvr_sceneobject_symbol_identity_test.cpp
               build_info_stub.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/projectutils.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/layer_service.cpp
               ../core/scene_grouping.cpp ../core/scene_node_operations.cpp
               ../core/utf8_utils.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/wx_path_utils.cpp
               ../core/runtime_storage.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/dummyprofilelibrary.cpp
               ../mvr/mvrimporter.cpp ../mvr/mvr_import_project_application.cpp


               ../core/fixture_visual_color.cpp
               ${PERASTAGE_TEST_MVR_CATALOG_SOURCES}
               ../viewer2d/fixture_label_overrides.cpp
               ../mvr/mvrexporter.cpp ../mvr/mvrexporter_application.cpp ../mvr/mvr_export_archive_writer.cpp ../mvr/mvr_export_transport.cpp ../mvr/mvr_export_resource_collection.cpp ../mvr/mvr_export_gdtf_resources.cpp ../mvr/mvr_export_preparation.cpp
               ../mvr/mvr_xml_document_writer.cpp ../mvr/mvr_xml_scene_object_writer.cpp ../mvr/mvr_xml_extension_writer.cpp
               ../core/scene_transform_integrity.cpp
               ../core/mvr_identity_recovery.cpp
               ../mvr/primitive_model_resources.cpp
               ../viewer3d/culling/bounds_cache_system.cpp
               ../viewer3d/culling/primitive_bounds_utils.cpp
               ../viewer3d/meshprimitives.cpp
               resource_sync_key_stub.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp
               ${LAYOUT_SOURCES})
target_include_directories(mvr_sceneobject_symbol_identity_test PRIVATE
                           . ../core ../models ../mvr ../gui ../viewer3d
                           ../viewer3d/culling ../viewer3d/resources ../third_party)
target_link_libraries(mvr_sceneobject_symbol_identity_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME MvrSceneObjectSymbolIdentity COMMAND mvr_sceneobject_symbol_identity_test)
set_perastage_test_labels(MvrSceneObjectSymbolIdentity LAYER legacy-compatibility DOMAINS mvr zip)
set_library_env(MvrSceneObjectSymbolIdentity)

add_executable(mvr_truss_roundtrip_structure_test mvr_truss_roundtrip_structure_test.cpp
               ../gui/project_mutation_host.cpp
               ../core/configmanager_scene_access.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_OBJECTS})
target_include_directories(mvr_truss_roundtrip_structure_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_truss_roundtrip_structure_test PRIVATE
                      perastage_command_transform perastage_scene_organization
                      perastage_live_request_executor perastage_osc_command_adapter
                      perastage_scene_properties ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME MvrTrussRoundtripStructure COMMAND mvr_truss_roundtrip_structure_test)
set_perastage_test_labels(MvrTrussRoundtripStructure LAYER standard-strict DOMAINS mvr gdtf)
set_library_env(MvrTrussRoundtripStructure)

# Reuse the existing real-project integration fixture dependency inventory.
get_target_property(POSITION_TOOL_PANEL_TEST_SOURCES mvr_truss_roundtrip_structure_test SOURCES)
list(REMOVE_ITEM POSITION_TOOL_PANEL_TEST_SOURCES mvr_truss_roundtrip_structure_test.cpp)
add_executable(position_tool_panel_test position_tool_panel_test.cpp
               ../gui/positiontoolpanel.cpp ${POSITION_TOOL_PANEL_TEST_SOURCES})
target_include_directories(position_tool_panel_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(position_tool_panel_test PRIVATE
                      perastage_command_transform perastage_scene_organization
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
find_program(POSITION_TOOL_XVFB_RUN xvfb-run)
if(UNIX AND NOT APPLE AND POSITION_TOOL_XVFB_RUN)
  add_test(NAME PositionToolPanel COMMAND "${POSITION_TOOL_XVFB_RUN}" -a "$<TARGET_FILE:position_tool_panel_test>")
else()
  add_test(NAME PositionToolPanel COMMAND position_tool_panel_test)
endif()
set_perastage_test_labels(PositionToolPanel LAYER integration DOMAINS gui command)
set_tests_properties(PositionToolPanel PROPERTIES TIMEOUT 60)
set_library_env(PositionToolPanel)

add_executable(mvr_exporter_compliance_test mvr_exporter_compliance_test.cpp
               mvr_gdtf_replacement_persistence_test.cpp
               ../gui/project_mutation_host.cpp ../core/configmanager_scene_access.cpp
               mvr_export_file_buffer_parity_test_support.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/configservices.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_SUPPORT_OBJECTS})
target_include_directories(mvr_exporter_compliance_test PRIVATE
                           . support ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_exporter_compliance_test PRIVATE
                      perastage_command_dmx perastage_scene_organization
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME MvrExporterCompliance COMMAND mvr_exporter_compliance_test)
set_perastage_test_labels(MvrExporterCompliance LAYER standard-strict DOMAINS mvr gdtf zip)
set_library_env(MvrExporterCompliance)

add_executable(mvr_importer_archive_characterization_test
               mvr_importer_archive_characterization_test.cpp
               ../core/configmanager_scene_access.cpp
               ../mvr/xchange/mvr_xchange_import.cpp
               build_info_stub.cpp
 ../core/configservices.cpp
 ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/trussdictionary.cpp ../core/trussloader.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_canonicalizer.cpp ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp gdtfloader_stub.cpp consolepanel_stub.cpp
               ${PERASTAGE_TEST_MVR_ROUNDTRIP_OBJECTS})
target_include_directories(mvr_importer_archive_characterization_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(mvr_importer_archive_characterization_test PRIVATE
                      perastage_inspection_mvr perastage_scene_organization
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME MvrImporterArchiveStrict
         COMMAND mvr_importer_archive_characterization_test strict)
set_perastage_test_labels(MvrImporterArchiveStrict LAYER standard-strict DOMAINS mvr zip)
add_test(NAME MvrImporterArchiveLegacy
         COMMAND mvr_importer_archive_characterization_test legacy)
set_perastage_test_labels(MvrImporterArchiveLegacy LAYER legacy-compatibility DOMAINS mvr zip)
add_test(NAME MvrImporterArchiveRecovery
         COMMAND mvr_importer_archive_characterization_test recovery)
set_perastage_test_labels(MvrImporterArchiveRecovery LAYER tolerant-recovery DOMAINS mvr zip)
add_test(NAME MvrImporterPackageAcquisition
         COMMAND mvr_importer_archive_characterization_test package)
set_perastage_test_labels(MvrImporterPackageAcquisition LAYER standard-strict DOMAINS mvr zip)
add_test(NAME MvrImportProjectApplication
         COMMAND mvr_importer_archive_characterization_test application)
set_perastage_test_labels(MvrImportProjectApplication
                          LAYER standard-strict DOMAINS mvr project architecture)
add_test(NAME MvrInspection
         COMMAND mvr_importer_archive_characterization_test inspection)
set_perastage_test_labels(MvrInspection
                          LAYER standard-strict DOMAINS mvr inspection architecture zip)
set_library_env(MvrImporterArchiveStrict)
set_library_env(MvrImporterArchiveLegacy)
set_library_env(MvrImporterArchiveRecovery)
set_library_env(MvrImporterPackageAcquisition)
set_library_env(MvrImportProjectApplication)
set_library_env(MvrInspection)

add_executable(rider_save_roundtrip_test rider_save_roundtrip_test.cpp
               build_info_stub.cpp
               pdftext_stub.cpp
               gdtfloader_stub.cpp
               consolepanel_stub.cpp
               ../core/riderimporter.cpp
               ../core/native_pipe.cpp
               ../core/stock_run.cpp
               ../core/rider_text_semantics.cpp
               ../core/units/units.cpp
               ../core/hoist_weight_distribution.cpp
               ../core/autopatcher.cpp ../core/autopatcher_defaults.cpp
               ../core/patchmanager.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/projectutils.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/utf8_utils.cpp
               ../core/scene_grouping.cpp ../core/scene_node_operations.cpp
               ../core/layer_service.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/wx_path_utils.cpp
               ../core/runtime_storage.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/dummyprofilelibrary.cpp
               ../mvr/mvrimporter.cpp ../mvr/mvr_import_project_application.cpp


               ../core/fixture_visual_color.cpp
               ${PERASTAGE_TEST_MVR_CATALOG_SOURCES}
               ../viewer2d/fixture_label_overrides.cpp
               ../mvr/mvrexporter.cpp ../mvr/mvrexporter_application.cpp ../mvr/mvr_export_archive_writer.cpp ../mvr/mvr_export_transport.cpp ../mvr/mvr_export_resource_collection.cpp ../mvr/mvr_export_gdtf_resources.cpp ../mvr/mvr_export_preparation.cpp
               ../mvr/mvr_xml_document_writer.cpp ../mvr/mvr_xml_scene_object_writer.cpp ../mvr/mvr_xml_extension_writer.cpp
               ../core/scene_transform_integrity.cpp
               ../core/mvr_identity_recovery.cpp
               ../mvr/primitive_model_resources.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp
               ${LAYOUT_SOURCES})
target_include_directories(rider_save_roundtrip_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_sources(rider_save_roundtrip_test PRIVATE live_build_test.cpp ../core/gdtf_fixture_insertion_preparation.cpp
               ../gui/loose_model.cpp ../viewer3d/loader_obj.cpp)
target_link_libraries(rider_save_roundtrip_test PRIVATE perastage_scene_build perastage_cli_support ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderSaveRoundtrip COMMAND rider_save_roundtrip_test
         ${CMAKE_CURRENT_SOURCE_DIR}/data/rider_fixtureid_basic.txt)
set_perastage_test_labels(RiderSaveRoundtrip LAYER perastage-extension DOMAINS rider project gdtf)
set_library_env(RiderSaveRoundtrip)
add_test(NAME LiveSceneBuild COMMAND rider_save_roundtrip_test --live-build ${CMAKE_CURRENT_SOURCE_DIR}/../library)
set_perastage_test_labels(LiveSceneBuild LAYER perastage-extension DOMAINS rider project gdtf)
set_library_env(LiveSceneBuild)

# Compile the common Rider importer implementation once for the focused tests.
add_library(perastage_test_rider_import_objects OBJECT
            ../core/autopatcher.cpp ../core/autopatcher_defaults.cpp
            ../core/configmanager.cpp
            ../core/hoist_weight_distribution.cpp
            ../core/library/library_bootstrap.cpp
            ../core/patchmanager.cpp
            ../core/projectutils.cpp
            ../core/rider_text_semantics.cpp
            ../core/riderimporter.cpp
               ../core/native_pipe.cpp
               ../core/stock_run.cpp
            ../core/units/units.cpp
            ../models/fixture.cpp
            ../models/layer.cpp
            ../models/sceneobject.cpp
            ../models/truss.cpp
            ${LAYOUT_SOURCES})
target_include_directories(perastage_test_rider_import_objects PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(perastage_test_rider_import_objects PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2 perastage_uuid)
target_link_libraries(perastage_test_rider_import_objects PRIVATE perastage_runtime_storage)
set(PERASTAGE_TEST_RIDER_IMPORT_OBJECTS
    $<TARGET_OBJECTS:perastage_test_rider_import_objects>)

add_executable(riderimporter_fixtureid_test rider_import_fixtureid_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(riderimporter_fixtureid_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(riderimporter_fixtureid_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderImporterFixtureIds COMMAND riderimporter_fixtureid_test
         ${CMAKE_CURRENT_SOURCE_DIR}/data/rider_fixtureid_basic.txt
         ${CMAKE_CURRENT_SOURCE_DIR}/data/rider_fixtureid_over100.txt)
set_library_env(RiderImporterFixtureIds)

add_executable(rider_import_order_test rider_import_order_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_import_order_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_import_order_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderImportOrder COMMAND rider_import_order_test
         ${CMAKE_CURRENT_SOURCE_DIR}/data/rider_fixture_order.txt)
set_library_env(RiderImportOrder)

add_executable(rider_import_linear_order_test rider_import_linear_order_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_import_linear_order_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_import_linear_order_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderImportLinearOrder COMMAND rider_import_linear_order_test
         ${CMAKE_CURRENT_SOURCE_DIR}/data/rider_fixture_linear_order.txt)
set_library_env(RiderImportLinearOrder)

add_executable(rider_import_preserve_existing_test rider_import_preserve_existing_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_import_preserve_existing_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_import_preserve_existing_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderImportPreserveExisting COMMAND rider_import_preserve_existing_test)
set_library_env(RiderImportPreserveExisting)

add_executable(rider_import_category_test rider_import_category_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_import_category_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_import_category_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderImportCategory COMMAND rider_import_category_test)
set_library_env(RiderImportCategory)

add_executable(rider_autopatch_test rider_autopatch_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_onech_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_autopatch_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_autopatch_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderAutoPatch COMMAND rider_autopatch_test
         ${CMAKE_CURRENT_SOURCE_DIR}/data/rider_fixtureid_basic.txt)
set_library_env(RiderAutoPatch)
set_tests_properties(RiderAutoPatch PROPERTIES TIMEOUT 60)

add_executable(rider_layer_mode_test rider_layer_mode_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_layer_mode_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_layer_mode_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderLayerMode COMMAND rider_layer_mode_test
         ${CMAKE_CURRENT_SOURCE_DIR}/data/rider_layer_mode.txt)
set_library_env(RiderLayerMode)

add_executable(hoist_weight_distribution_test hoist_weight_distribution_test.cpp
               ../core/hoist_weight_distribution.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp)
target_include_directories(hoist_weight_distribution_test PRIVATE
                           ../core ../models ../third_party)
target_link_libraries(hoist_weight_distribution_test PRIVATE ${wxWidgets_LIBRARIES} perastage_uuid)
add_test(NAME HoistWeightDistribution COMMAND hoist_weight_distribution_test)

add_executable(rider_filter_preview_test rider_filter_preview_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_filter_preview_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_filter_preview_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderFilterPreview COMMAND rider_filter_preview_test)
set_library_env(RiderFilterPreview)

add_executable(rider_comments_test rider_comments_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_comments_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_comments_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderComments COMMAND rider_comments_test)
set_library_env(RiderComments)

add_executable(rider_floor_default_hang_test rider_floor_default_hang_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_floor_default_hang_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_floor_default_hang_test PRIVATE ${wxWidgets_LIBRARIES}
                                                            tinyxml2::tinyxml2)
add_test(NAME RiderFloorDefaultHang COMMAND rider_floor_default_hang_test)
set_library_env(RiderFloorDefaultHang)

add_executable(rider_led_screen_object_test rider_led_screen_object_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_led_screen_object_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_led_screen_object_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderLedScreenObject COMMAND rider_led_screen_object_test)
set_library_env(RiderLedScreenObject)

add_executable(rider_hoist_import_test rider_hoist_import_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/riderimporter.cpp
               ../core/native_pipe.cpp
               ../core/stock_run.cpp
               ../core/rider_text_semantics.cpp
               ../core/units/units.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/hoist_weight_distribution.cpp
               ../core/autopatcher.cpp ../core/autopatcher_defaults.cpp
               ../core/patchmanager.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/projectutils.cpp
               ../core/library/library_bootstrap.cpp
               ../core/logger.cpp
               ../core/dummyprofilelibrary.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp
               ${LAYOUT_SOURCES})
target_include_directories(rider_hoist_import_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_hoist_import_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderHoistImport COMMAND rider_hoist_import_test)
set_library_env(RiderHoistImport)

add_executable(rider_lx_sides_import_test rider_lx_sides_import_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_lx_sides_import_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_lx_sides_import_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderLxSidesImport COMMAND rider_lx_sides_import_test)
set_library_env(RiderLxSidesImport)

add_executable(rider_pipe_import_test rider_pipe_import_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_pipe_import_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_pipe_import_test PRIVATE ${wxWidgets_LIBRARIES}
                                                     tinyxml2::tinyxml2)
add_test(NAME RiderPipeImport COMMAND rider_pipe_import_test)
set_library_env(RiderPipeImport)

add_executable(rider_rigging_target_normalization_contracts_test
               rider_rigging_target_normalization_contracts_test.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/riderimporter.cpp
               ../core/native_pipe.cpp
               ../core/stock_run.cpp
               ../core/rider_text_semantics.cpp
               ../core/units/units.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/hoist_weight_distribution.cpp
               ../core/autopatcher.cpp ../core/autopatcher_defaults.cpp
               ../core/patchmanager.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/projectutils.cpp
               ../core/library/library_bootstrap.cpp
               ../core/logger.cpp
               ../core/dummyprofilelibrary.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp
               ${LAYOUT_SOURCES})
target_include_directories(rider_rigging_target_normalization_contracts_test PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_rigging_target_normalization_contracts_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderRiggingTargetNormalizationContracts
         COMMAND rider_rigging_target_normalization_contracts_test)
set_library_env(RiderRiggingTargetNormalizationContracts)
set_perastage_test_labels(RiderRiggingTargetNormalizationContracts
                          LAYER standard-strict DOMAINS rider import parser)

add_executable(rider_import_benchmark rider_import_benchmark.cpp
               riderimporter_stubs.cpp
               gdtfloader_stub.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/configservices.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ${PERASTAGE_TEST_RIDER_IMPORT_OBJECTS})
target_include_directories(rider_import_benchmark PRIVATE
                           . ../core ../models ../mvr ../gui ../third_party)
target_link_libraries(rider_import_benchmark PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME RiderImportBenchmark COMMAND rider_import_benchmark
         ${CMAKE_CURRENT_SOURCE_DIR}/data/rider_large.txt 1)
set_library_env(RiderImportBenchmark)


add_executable(fixture_symbol_projection_test fixture_symbol_projection_test.cpp
               ../viewer3d/render/opaque_pass_utils.cpp)
target_include_directories(fixture_symbol_projection_test PRIVATE
                           ../viewer3d ../viewer3d/render ../viewer2d ../models)
add_test(NAME FixtureSymbolProjection COMMAND fixture_symbol_projection_test)
add_bash_policy_test(FixtureSymbolProjectionParity ${CMAKE_SOURCE_DIR}/tests/check_fixture_symbol_projection_parity.sh)
set_tests_properties(FixtureSymbolProjectionParity PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_executable(meshprimitives_cube_normals_test meshprimitives_cube_normals_test.cpp
               ../viewer3d/meshprimitives.cpp)
target_include_directories(meshprimitives_cube_normals_test PRIVATE ../viewer3d)
add_test(NAME MeshPrimitivesCubeNormals COMMAND meshprimitives_cube_normals_test)

add_executable(sketch_post_process_policy_test
               sketch_post_process_policy_test.cpp)
target_include_directories(sketch_post_process_policy_test PRIVATE
                           ../viewer3d ../viewer3d/render ../viewer3d/interfaces
                           ../viewer2d)
add_test(NAME SketchPostProcessPolicy COMMAND sketch_post_process_policy_test)
add_bash_policy_test(SketchPostProcessArchitecture
                     ${CMAKE_SOURCE_DIR}/tests/check_sketch_post_process_architecture.sh)
set_tests_properties(SketchPostProcessArchitecture PROPERTIES
                     WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

# Compile the shared GDTF loader implementation once for its focused tests.
add_library(perastage_test_gdtfloader_objects OBJECT
            ../core/gdtf_canonicalizer.cpp
            ../core/gdtf_document_mutation.cpp
            ../core/gdtf_mutation_audit.cpp
            ../viewer3d/gdtfloader.cpp
            ../viewer3d/loader3ds.cpp
            ../viewer3d/loaderglb.cpp
            ../viewer3d/meshprimitives.cpp)
target_include_directories(perastage_test_gdtfloader_objects PRIVATE
                           . ../viewer3d ../models ../gui ../third_party)
target_link_libraries(perastage_test_gdtfloader_objects PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_test_gdtf_archive_reader)
set(PERASTAGE_TEST_GDTFLOADER_OBJECTS
    $<TARGET_OBJECTS:perastage_test_gdtfloader_objects>)

add_executable(gdtfloader_primitive_test gdtfloader_primitive_test.cpp
               build_info_stub.cpp
               ../core/runtime_storage.cpp
               ../core/logger.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_GDTFLOADER_OBJECTS})
target_include_directories(gdtfloader_primitive_test PRIVATE
                           . ../viewer3d ../models ../gui ../third_party)
target_link_libraries(gdtfloader_primitive_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2 perastage_test_gdtf_archive_reader)
add_test(NAME GdtfLoaderPrimitiveFallback COMMAND gdtfloader_primitive_test)
set_library_env(GdtfLoaderPrimitiveFallback)

add_executable(fixture_symbol_source_test fixture_symbol_source_test.cpp
               build_info_stub.cpp
               ../viewer3d/resources/fixture_symbol_source.cpp
               ../viewer3d/gdtfloader.cpp
               ../core/gdtf_document_mutation.cpp
               ../viewer3d/loader3ds.cpp
               ../viewer3d/loaderglb.cpp
               ../viewer3d/meshprimitives.cpp
               ../core/symbols/fixture_symbol_availability.cpp
               ../core/symbols/fixture_symbol_svg_cache.cpp
               ../core/symbols/fixture_symbol_resource_revision.cpp
               ../core/symbols/fixture_symbol_resource_contract.cpp
               ../core/symbols/PerastageSvgSymbol.cpp
               ../core/symbols/fixture_symbol_resolution.cpp
               ../core/filesystem_path_utils.cpp
               ../core/runtime_storage.cpp
               ../core/logger.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               consolepanel_stub.cpp)
target_include_directories(fixture_symbol_source_test PRIVATE
                           . ../core ../viewer3d ../viewer3d/resources
                           ../models ../gui ../third_party)
target_link_libraries(fixture_symbol_source_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_test_gdtf_archive_reader)
add_test(NAME FixtureSymbolSource COMMAND fixture_symbol_source_test)
set_library_env(FixtureSymbolSource)

add_executable(loader3ds_input_validation_test loader3ds_input_validation_test.cpp
               ../core/filesystem_path_utils.cpp
               ../viewer3d/loader3ds.cpp ../viewer3d/loaderglb.cpp
               ../viewer3d/loader_obj.cpp)
target_include_directories(loader3ds_input_validation_test PRIVATE
                           . ../core ../viewer3d ../models ../third_party)
target_link_libraries(loader3ds_input_validation_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME Loader3dsInputValidation COMMAND loader3ds_input_validation_test)
set_tests_properties(Loader3dsInputValidation PROPERTIES TIMEOUT 20)

add_executable(loader3ds_native_dimensions_test loader3ds_native_dimensions_test.cpp
               ../core/geometry_bounds_resolver.cpp
               ../core/filesystem_path_utils.cpp
               ../viewer3d/loader3ds.cpp
               ../viewer3d/loaderglb.cpp
               consolepanel_stub.cpp)
target_include_directories(loader3ds_native_dimensions_test PRIVATE
                           . ../core ../viewer3d ../models ../gui ../third_party)
target_link_libraries(loader3ds_native_dimensions_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME Loader3dsNativeDimensions COMMAND loader3ds_native_dimensions_test)
set_library_env(Loader3dsNativeDimensions)

add_executable(gdtfloader_channel_modes_test gdtfloader_channel_modes_test.cpp
               ../core/runtime_storage.cpp
               ../core/logger.cpp
               build_info_stub.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_GDTFLOADER_OBJECTS})
target_include_directories(gdtfloader_channel_modes_test PRIVATE
                           . ../viewer3d ../models ../gui ../third_party)
target_link_libraries(gdtfloader_channel_modes_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2 perastage_test_gdtf_archive_reader)
add_test(NAME GdtfLoaderChannelModeSummaries COMMAND gdtfloader_channel_modes_test)
set_library_env(GdtfLoaderChannelModeSummaries)

add_executable(gdtfloader_geometry_roots_test gdtfloader_geometry_roots_test.cpp
               build_info_stub.cpp
               ../core/runtime_storage.cpp
               ../core/logger.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_GDTFLOADER_OBJECTS})
target_include_directories(gdtfloader_geometry_roots_test PRIVATE
                           . ../viewer3d ../models ../gui ../third_party)
target_link_libraries(gdtfloader_geometry_roots_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2 perastage_test_gdtf_archive_reader)
target_link_libraries(gdtfloader_geometry_roots_test PRIVATE perastage_fixture_pose)
add_test(NAME GdtfLoaderGeometryRoots COMMAND gdtfloader_geometry_roots_test)
set_library_env(GdtfLoaderGeometryRoots)

add_executable(gdtfloader_file_model_cache_identity_test
               gdtfloader_file_model_cache_identity_test.cpp
               build_info_stub.cpp
               ../core/runtime_storage.cpp
               ../core/logger.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_GDTFLOADER_OBJECTS})
target_include_directories(gdtfloader_file_model_cache_identity_test PRIVATE
                           . ../viewer3d ../models ../gui ../third_party)
target_link_libraries(gdtfloader_file_model_cache_identity_test PRIVATE
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_test_gdtf_archive_reader)
add_test(NAME GdtfLoaderFileModelCacheIdentity
         COMMAND gdtfloader_file_model_cache_identity_test)
set_library_env(GdtfLoaderFileModelCacheIdentity)

add_executable(gdtfloader_set_properties_test gdtfloader_set_properties_test.cpp
               ${standalone_definition_sources}
               gdtf_basic_definition_test.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/runtime_storage.cpp
               ../core/logger.cpp
               consolepanel_stub.cpp
               ${PERASTAGE_TEST_GDTFLOADER_OBJECTS})
target_include_directories(gdtfloader_set_properties_test PRIVATE "${CMAKE_BINARY_DIR}/core/generated"
                           . ../core ../viewer3d ../models ../gui ../third_party)
target_link_libraries(gdtfloader_set_properties_test PRIVATE perastage_inspection_gdtf ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2 perastage_test_gdtf_archive_reader)
add_test(NAME GdtfLoaderSetPropertiesMutation COMMAND gdtfloader_set_properties_test)
set_library_env(GdtfLoaderSetPropertiesMutation)
add_dependencies(gdtfloader_set_properties_test perastage_generated_dummy_gdtf)
add_test(NAME GdtfBasicDefinition COMMAND gdtfloader_set_properties_test
         --basic "${PERASTAGE_GENERATED_DUMMY_GDTF_ARCHIVE}")
set_library_env(GdtfBasicDefinition)
set_perastage_test_labels(GdtfBasicDefinition LAYER standard-strict DOMAINS core gdtf zip)

add_library(perastage_test_fixture_symbol_diagnostics STATIC
            ../core/symbols/FixtureSymbolDiagnostics.cpp)
target_include_directories(perastage_test_fixture_symbol_diagnostics PUBLIC
                           ../core)

add_executable(symbol_fixture_applier_gdtf_test symbol_fixture_applier_gdtf_test.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../gui/windows/symbol_fixture_applier.cpp
               ../core/symbols/fixture_symbol_application.cpp
               ../core/symbols/fixture_symbol_state.cpp
               ../core/symbols/standard_gdtf_completion.cpp
               ../core/symbols/standard_gdtf_svg.cpp
               ../core/gdtf_mutation_policy.cpp
               ../gui/fixtures/fixture_gdtf_resolution.cpp
               ../core/fixture_gdtf_derivative_publication.cpp
               ../core/fixture_gdtf_derivative_contract.cpp
               ../core/symbols/fixture_symbol_availability.cpp
               ../core/symbols/fixture_symbol_svg_cache.cpp
               ../core/symbols/fixture_symbol_resource_revision.cpp
               ../core/symbols/Symbol2DSvg.cpp
               ../gui/windows/symbol_preview_exporter.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/filesystem_path_utils.cpp
               ../core/guiconfigservices.cpp
               ../core/gdtfdictionary.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/utf8_utils.cpp
               ../core/scene_grouping.cpp ../core/scene_node_operations.cpp
               ../core/layer_service.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/projectutils.cpp
               ../core/library/library_bootstrap.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/wx_path_utils.cpp
               ../core/runtime_storage.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/dummyprofilelibrary.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp
               ../viewer3d/gdtfloader.cpp
               ../core/gdtf_document_mutation.cpp
               ../viewer3d/loader3ds.cpp
               ../viewer3d/loaderglb.cpp
               ../viewer3d/meshprimitives.cpp
               ../mvr/mvrimporter.cpp ../mvr/mvr_import_project_application.cpp


               ../core/fixture_visual_color.cpp
               ${PERASTAGE_TEST_MVR_CATALOG_SOURCES}
               ../viewer2d/fixture_label_overrides.cpp
               ../mvr/mvrexporter.cpp ../mvr/mvrexporter_application.cpp ../mvr/mvr_export_archive_writer.cpp ../mvr/mvr_export_transport.cpp ../mvr/mvr_export_resource_collection.cpp ../mvr/mvr_export_gdtf_resources.cpp ../mvr/mvr_export_preparation.cpp
               ../mvr/mvr_xml_document_writer.cpp ../mvr/mvr_xml_scene_object_writer.cpp ../mvr/mvr_xml_extension_writer.cpp
               ../core/scene_transform_integrity.cpp
               ../core/mvr_identity_recovery.cpp
               ../mvr/primitive_model_resources.cpp
               consolepanel_stub.cpp
               ${LAYOUT_SOURCES})
target_include_directories(symbol_fixture_applier_gdtf_test PRIVATE
                           . ../core ../models ../gui ../viewer3d ../third_party)
target_link_libraries(symbol_fixture_applier_gdtf_test PRIVATE
    ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
    perastage_test_gdtf_archive_reader
    perastage_test_fixture_symbol_diagnostics)
add_test(NAME SymbolFixtureApplierGdtfMutation COMMAND symbol_fixture_applier_gdtf_test)
set_library_env(SymbolFixtureApplierGdtfMutation)

add_executable(gdtf_catalog_cache_test
               gdtf_catalog_cache_test.cpp
               ../core/gdtf_catalog_service.cpp
               ../core/cache_paths.cpp
               ../core/cache_service.cpp ../core/cache_limits.cpp
               ../core/filesystem_path_utils.cpp
               ../core/logger.cpp
               ../mvr/gdtf_catalog_parser.cpp)
target_include_directories(gdtf_catalog_cache_test PRIVATE ../core ../third_party)
target_link_libraries(gdtf_catalog_cache_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME GdtfCatalogCache COMMAND gdtf_catalog_cache_test)
set_perastage_test_labels(GdtfCatalogCache
                         LAYER standard-strict DOMAINS core gdtf)

add_executable(gdtf_catalog_browser_model_test
               gdtf_catalog_browser_model_test.cpp
               ../core/gdtf_catalog_browser_model.cpp
               ../mvr/gdtf_catalog_parser.cpp)
target_include_directories(gdtf_catalog_browser_model_test PRIVATE ../core ../third_party)
add_test(NAME GdtfCatalogBrowserModel COMMAND gdtf_catalog_browser_model_test)
set_perastage_test_labels(GdtfCatalogBrowserModel
                         LAYER standard-strict DOMAINS core gdtf)

add_executable(gdtf_catalog_dialog_test
               gdtf_catalog_dialog_test.cpp
               ../gui/gdtfsearchdialog.cpp
               ../gui/gdtf_catalog_details_panel.cpp
               ../core/gdtf_catalog_browser_model.cpp
               ../mvr/gdtf_catalog_parser.cpp)
target_include_directories(gdtf_catalog_dialog_test PRIVATE ../gui ../core ../third_party)
target_link_libraries(gdtf_catalog_dialog_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME GdtfCatalogDialog COMMAND gdtf_catalog_dialog_test)
set_tests_properties(GdtfCatalogDialog PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)
set_perastage_test_labels(GdtfCatalogDialog
                         LAYER standard-strict DOMAINS gui gdtf)

add_bash_policy_test(GdtfCatalogBrowserBoundary
                    ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_catalog_browser_boundary.sh
                    LABELS standard-strict architecture core gui gdtf)

add_executable(symbol_fixture_apply_presentation_test
               symbol_fixture_apply_presentation_test.cpp
               ../gui/windows/symbol_fixture_apply_presentation.cpp)
target_include_directories(symbol_fixture_apply_presentation_test PRIVATE
                           ../core ../models ../gui)
add_test(NAME SymbolFixtureApplyPresentation
         COMMAND symbol_fixture_apply_presentation_test)

add_executable(mvr_patched_gdtf_export_test mvr_patched_gdtf_export_test.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../mvr/mvrexporter.cpp ../mvr/mvrexporter_application.cpp ../mvr/mvr_export_archive_writer.cpp ../mvr/mvr_export_transport.cpp ../mvr/mvr_export_resource_collection.cpp ../mvr/mvr_export_gdtf_resources.cpp ../mvr/mvr_export_preparation.cpp
               ../mvr/mvr_xml_document_writer.cpp ../mvr/mvr_xml_scene_object_writer.cpp ../mvr/mvr_xml_extension_writer.cpp
               ../core/scene_transform_integrity.cpp
               ../core/mvr_identity_recovery.cpp
               ../mvr/primitive_model_resources.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/projectutils.cpp
               ../core/library/library_bootstrap.cpp
               ../core/gdtfdictionary.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/utf8_utils.cpp
               ../core/scene_grouping.cpp ../core/scene_node_operations.cpp
               ../core/layer_service.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/trussdictionary.cpp
               ../core/trussloader.cpp
               ../core/wx_path_utils.cpp
               ../core/runtime_storage.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/dummyprofilelibrary.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp
               ../viewer3d/gdtfloader.cpp
               ../core/gdtf_document_mutation.cpp
               ../viewer3d/loader3ds.cpp
               ../viewer3d/loaderglb.cpp
               ../viewer3d/meshprimitives.cpp
               ../mvr/mvrimporter.cpp ../mvr/mvr_import_project_application.cpp


               ../core/fixture_visual_color.cpp
               ${PERASTAGE_TEST_MVR_CATALOG_SOURCES}
               ../viewer2d/fixture_label_overrides.cpp
               consolepanel_stub.cpp
               ${LAYOUT_SOURCES})
target_include_directories(mvr_patched_gdtf_export_test PRIVATE
                           . ../core ../models ../mvr ../gui ../viewer3d ../third_party)
target_link_libraries(mvr_patched_gdtf_export_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2 perastage_test_gdtf_archive_reader)
add_test(NAME MvrPatchedGdtfExportMutation COMMAND mvr_patched_gdtf_export_test)
set_perastage_test_labels(MvrPatchedGdtfExportMutation LAYER perastage-extension DOMAINS mvr gdtf zip)
set_library_env(MvrPatchedGdtfExportMutation)


add_executable(user_preferences_store_test
               user_preferences_store_test.cpp
               ../core/gdtf_mutation_policy.cpp
               ../core/configservices.cpp)
target_include_directories(user_preferences_store_test PRIVATE ../core ../third_party ../models ../mvr)
target_link_libraries(user_preferences_store_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME UserPreferencesStore COMMAND user_preferences_store_test)

add_executable(project_session_test
               project_session_test.cpp
               ../core/configservices.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp)
target_include_directories(project_session_test PRIVATE ../core ../models ../third_party)
target_link_libraries(project_session_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME ProjectSession COMMAND project_session_test)


add_executable(filesystem_identity_test
               filesystem_identity_test.cpp
               build_info_stub.cpp
               ../core/filesystem_path_utils.cpp
               ../core/trussloader.cpp
               ../core/wx_path_utils.cpp
               ../core/runtime_storage.cpp
               ../core/truss_gdtf_builder.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/logger.cpp
               ../core/apppaths.cpp
               ../core/diagnostics/DiagnosticPaths.cpp)
target_include_directories(filesystem_identity_test PRIVATE ../core ../models ../third_party)
target_link_libraries(filesystem_identity_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME FilesystemIdentity COMMAND filesystem_identity_test)


add_executable(selection_state_test
               selection_state_test.cpp
               ../core/configservices.cpp)
target_include_directories(selection_state_test PRIVATE ../core ../third_party ../models)
target_link_libraries(selection_state_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME SelectionState COMMAND selection_state_test)

add_executable(history_manager_test
               history_manager_test.cpp
               ../core/configservices.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp)
target_include_directories(history_manager_test PRIVATE ../core ../models ../third_party)
target_link_libraries(history_manager_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME HistoryManager COMMAND history_manager_test)

add_executable(continuous_placement_scene_test
               ../core/units/units.cpp
               continuous_placement_scene_test.cpp
               ../models/continuous_placement_state.cpp)
target_link_libraries(continuous_placement_scene_test PRIVATE perastage_scene_organization)
add_test(NAME ContinuousPlacementScene COMMAND continuous_placement_scene_test)

add_executable(viewer2d_render_frame_plan_test
               viewer2d_render_frame_plan_test.cpp
               ../viewer2d/render/viewer2d_render_frame_plan.cpp)
target_include_directories(viewer2d_render_frame_plan_test PRIVATE
                           ../viewer2d ../viewer2d/render ../viewer3d)
add_test(NAME Viewer2DRenderFramePlan COMMAND viewer2d_render_frame_plan_test)

add_executable(viewer2d_coordinate_math_test
               viewer2d_coordinate_math_test.cpp
               ../viewer2d/viewer2d_coordinate_math.cpp
               ../core/pixel_coordinate_math.cpp)
target_include_directories(viewer2d_coordinate_math_test PRIVATE
                           ../viewer2d ../viewer3d ../core)
add_test(NAME Viewer2DCoordinateMath COMMAND viewer2d_coordinate_math_test)

add_executable(layer_visibility_state_test
               layer_visibility_state_test.cpp
               ../core/configservices.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp)
target_include_directories(layer_visibility_state_test PRIVATE ../core ../models ../third_party)
target_link_libraries(layer_visibility_state_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME LayerVisibilityState COMMAND layer_visibility_state_test)



add_executable(layout_image_resource_registry_test
               layout_image_resource_registry_test.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/layouts/LayoutManager.cpp
               ../core/layouts/LayoutImageResourceRegistry.cpp
               ../core/layouts/LayoutDefaultsLoader.cpp
               ../core/layouts/LayoutCollection.cpp
               ../core/layouts/LayoutTemplateSerializer.cpp
               ../core/layouts/LayoutTemplatePackageService.cpp
               ../core/projectutils.cpp
               ../core/runtime_storage.cpp
               ../core/library/library_bootstrap.cpp
               ../core/logger.cpp
               ../models/mvrscene.cpp
               mvr_io_stubs.cpp)
target_include_directories(layout_image_resource_registry_test PRIVATE
                           . ../core ../core/layouts ../models ../third_party)
target_link_libraries(layout_image_resource_registry_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME LayoutImageResourceRegistry COMMAND layout_image_resource_registry_test)
set_library_env(LayoutImageResourceRegistry)

add_executable(project_session_io_test
               project_session_io_test.cpp
               ../core/configservices.cpp)
target_include_directories(project_session_io_test PRIVATE ../core ../third_party ../models)
target_link_libraries(project_session_io_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME ProjectSessionIO COMMAND project_session_io_test)

add_executable(project_fixture_symbols_test
               project_fixture_symbols_test.cpp
               support/gdtf_test_fixture_builder.cpp
               ../core/configservices.cpp)
target_include_directories(project_fixture_symbols_test PRIVATE
                           ../core ../third_party ../models)
target_link_libraries(project_fixture_symbols_test PRIVATE
                      ${wxWidgets_LIBRARIES} perastage_project_fixture_symbols
                      perastage_test_required_fixture_svg)
add_test(NAME ProjectFixtureSymbols COMMAND project_fixture_symbols_test)
set_perastage_test_labels(ProjectFixtureSymbols
                          LAYER perastage-extension DOMAINS core project symbols zip)

add_executable(startup_profile_test
               startup_profile_test.cpp
               ../core/startup_profile.cpp)
target_include_directories(startup_profile_test PRIVATE ../core)
add_test(NAME StartupProfile COMMAND startup_profile_test)

add_executable(native_gui_publication_test
               native_gui_publication_test.cpp ../gui/native_gui_publication.cpp)
target_include_directories(native_gui_publication_test PRIVATE ../gui)
target_link_libraries(native_gui_publication_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME NativeGuiPublication COMMAND native_gui_publication_test)
set_tests_properties(NativeGuiPublication PROPERTIES LABELS "gui;startup;integration")

add_executable(layout_view_preset_test
               layout_view_preset_test.cpp
               ../core/layoutviewpresets.cpp)
target_include_directories(layout_view_preset_test PRIVATE ../core ../gui)
add_test(NAME LayoutViewPreset COMMAND layout_view_preset_test)

add_bash_policy_test(MainToolbarContract
                     ${CMAKE_CURRENT_SOURCE_DIR}/check_main_toolbar_contract.sh
                     LABELS "gui;architecture")
add_bash_policy_test(MainWindowMenuRoutingContract
                     ${CMAKE_CURRENT_SOURCE_DIR}/check_mainwindow_menu_routing_contract.sh
                     LABELS "gui;architecture")
add_bash_policy_test(MainWindowGdtfDownloadBoundary
                     ${CMAKE_CURRENT_SOURCE_DIR}/check_mainwindow_gdtf_download_boundary.sh
                     LABELS "gui;architecture;gdtf")
add_bash_policy_test(StartupWindowPublication
                     ${CMAKE_CURRENT_SOURCE_DIR}/check_startup_window_publication.sh
                     LABELS "gui;startup;architecture")


add_executable(support_resolution_test
               support_resolution_test.cpp)
target_include_directories(support_resolution_test PRIVATE ../models)
add_test(NAME SupportResolution COMMAND support_resolution_test)

add_executable(symbol2d_image_builder_parallel_test
               symbol2d_image_builder_parallel_test.cpp
               ../core/symbols/Symbol2DImageBuilder.cpp
               ../core/geometry/RdpSimplifier.cpp)
target_include_directories(symbol2d_image_builder_parallel_test PRIVATE ../core)
add_test(NAME Symbol2DImageBuilderParallelExactEquality
         COMMAND symbol2d_image_builder_parallel_test)

add_executable(fixture_symbol_baseline_test
               fixture_symbol_baseline_test.cpp
               ../core/symbols/Symbol2DImageBuilder.cpp
               ../core/symbols/SymbolGeometrySimplifier.cpp
               ../core/geometry/RdpSimplifier.cpp
               ../core/logger.cpp
               ../core/diagnostics/DiagnosticPaths.cpp
               ../core/filesystem_path_utils.cpp
               ../gui/tools/symbol_physical_calibration_core.cpp
               ../core/symbols/Symbol2DSvg.cpp
               ../gui/windows/symbol_preview_exporter.cpp)
target_compile_definitions(fixture_symbol_baseline_test PRIVATE
    FIXTURE_SYMBOL_BASELINE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/fixture_symbols")
target_include_directories(fixture_symbol_baseline_test PRIVATE
    ../core ../models ../gui ../third_party ${wxWidgets_INCLUDE_DIRS})
target_link_libraries(fixture_symbol_baseline_test PRIVATE
    ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
    perastage_test_fixture_symbol_diagnostics)
add_test(NAME FixtureSymbolStructuralBaseline COMMAND fixture_symbol_baseline_test)

set(FIXTURE_SYMBOL_PROCESSING_WORKER_TEST_SOURCES
    fixture_symbol_processing_worker_test.cpp
    ../gui/services/fixture_symbol_processing_worker.cpp
    ../core/symbols/FixtureSymbolDiagnostics.cpp)

foreach(worker_backend normal compatibility)
    set(test_target fixture_symbol_processing_worker_${worker_backend}_test)
    add_executable(${test_target} ${FIXTURE_SYMBOL_PROCESSING_WORKER_TEST_SOURCES})
    target_include_directories(${test_target} PRIVATE ../core ../gui)
    if(worker_backend STREQUAL "compatibility")
        target_compile_definitions(${test_target} PRIVATE
            PERASTAGE_MACOS15_LEGACY_THREAD_COMPAT=1)
    endif()
    add_test(NAME FixtureSymbolProcessingWorker.${worker_backend}
             COMMAND ${test_target})
endforeach()

set(RIDER_FIXTURE_RESOLUTION_WORKER_TEST_SOURCES
    rider_fixture_resolution_worker_test.cpp
    ../gui/rider_fixture_resolution_worker.cpp)

foreach(worker_backend normal compatibility)
    set(test_target rider_fixture_resolution_worker_${worker_backend}_test)
    add_executable(${test_target}
                   ${RIDER_FIXTURE_RESOLUTION_WORKER_TEST_SOURCES})
    target_include_directories(${test_target} PRIVATE ../gui)
    if(worker_backend STREQUAL "compatibility")
        target_compile_definitions(${test_target} PRIVATE
            PERASTAGE_MACOS15_LEGACY_THREAD_COMPAT=1)
    endif()
    add_test(NAME RiderFixtureResolutionWorker.${worker_backend}
             COMMAND ${test_target})
endforeach()

add_executable(fixture_symbol_svg_cache_test
               fixture_symbol_svg_cache_test.cpp
               ../core/symbols/fixture_symbol_svg_cache.cpp
               ../core/symbols/fixture_symbol_resource_revision.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(fixture_symbol_svg_cache_test PRIVATE
                           ${CMAKE_SOURCE_DIR}/core
                           ${CMAKE_SOURCE_DIR}/third_party
                           ${wxWidgets_INCLUDE_DIRS})
target_link_libraries(fixture_symbol_svg_cache_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME FixtureSymbolSvgCache COMMAND fixture_symbol_svg_cache_test)

set(PERASTAGE_CONFIGMANAGER_TEST_TARGETS
    project_preserved_fields_roundtrip_test
    fixture_label_overrides_reconcile_test
    gdtf_dictionary_color_roundtrip_test
    gdtf_dictionary_color_mode_propagation_test
    dictionary_seed_merge_backup_test
    active_dictionary_workflow_test
    save_load_roundtrip_test
    mvr_focus_integrity_test
    mvr_class_integrity_test
    mvr_symdef_integrity_test
    mvr_layer_matrix_test
    mvr_fixture_addresses_test
    mvr_identifier_integrity_test
    mvr_project_fixture_metadata_contracts_test
    project_support_userdata_roundtrip_test
    rider_truss_dictionary_normalization_test
    mvr_dmx_address_test
    mvr_support_userdata_roundtrip_test
    mvr_perastage_metadata_recovery_test
    mvr_layer_appearance_userdata_test
    mvr_fixture_category_roundtrip_test
    mvr_sceneobject_symbol_identity_test
    mvr_truss_roundtrip_structure_test
    position_tool_panel_test
    mvr_exporter_compliance_test
    rider_save_roundtrip_test
    riderimporter_fixtureid_test
    rider_import_order_test
    rider_import_linear_order_test
    rider_import_preserve_existing_test
    rider_import_category_test
    rider_autopatch_test
    rider_layer_mode_test
    rider_filter_preview_test
    rider_comments_test
    rider_floor_default_hang_test
    rider_led_screen_object_test
    rider_hoist_import_test
    rider_lx_sides_import_test
    rider_pipe_import_test
    rider_rigging_target_normalization_contracts_test
    rider_import_benchmark
    symbol_fixture_applier_gdtf_test
    mvr_patched_gdtf_export_test
    layout_image_resource_registry_test)
add_executable(scene_clipboard_test
               scene_clipboard_test.cpp
               ../core/scene_clipboard.cpp
               ../core/scene_grouping.cpp
               ../core/scene_node_operations.cpp
               ../core/configservices.cpp)
target_include_directories(scene_clipboard_test PRIVATE
                           ../core ../models ../third_party)
target_link_libraries(scene_clipboard_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME SceneClipboard COMMAND scene_clipboard_test)

add_executable(clipboard_placement_confirmation_test
               clipboard_placement_confirmation_test.cpp)
target_include_directories(clipboard_placement_confirmation_test PRIVATE ../core)
add_test(NAME ClipboardPlacementConfirmation
         COMMAND clipboard_placement_confirmation_test)

get_property(PERASTAGE_TEST_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(PERASTAGE_TEST_TARGET IN LISTS PERASTAGE_TEST_TARGETS)
    get_target_property(PERASTAGE_TEST_SOURCES ${PERASTAGE_TEST_TARGET} SOURCES)
    if("../core/native_pipe.cpp" IN_LIST PERASTAGE_TEST_SOURCES OR
       "$<TARGET_OBJECTS:perastage_test_rider_import_objects>" IN_LIST PERASTAGE_TEST_SOURCES)
        target_link_libraries(${PERASTAGE_TEST_TARGET} PRIVATE perastage_runtime_storage)
    endif()
    if(PERASTAGE_TEST_SOURCES AND
       "../core/gdtfdictionary.cpp" IN_LIST PERASTAGE_TEST_SOURCES AND
       NOT "../core/fixture_gdtf_derivative_contract.cpp" IN_LIST PERASTAGE_TEST_SOURCES)
        target_sources(${PERASTAGE_TEST_TARGET} PRIVATE
                       ../core/fixture_gdtf_derivative_contract.cpp)
        target_link_libraries(${PERASTAGE_TEST_TARGET} PRIVATE
                              perastage_test_required_fixture_svg)
    endif()
    if(PERASTAGE_TEST_SOURCES AND
       "../core/fixture_gdtf_derivative_contract.cpp" IN_LIST PERASTAGE_TEST_SOURCES AND
       NOT "../core/symbols/PerastageSvgSymbol.cpp" IN_LIST PERASTAGE_TEST_SOURCES)
        target_link_libraries(${PERASTAGE_TEST_TARGET} PRIVATE
                              perastage_test_required_fixture_svg)
    endif()
    if(NOT PERASTAGE_TEST_TARGET STREQUAL "perastage_test_diagnostics" AND
       PERASTAGE_TEST_SOURCES AND
       ("../core/logger.cpp" IN_LIST PERASTAGE_TEST_SOURCES OR
        "../core/configservices.cpp" IN_LIST PERASTAGE_TEST_SOURCES))
        target_link_libraries(${PERASTAGE_TEST_TARGET} PRIVATE perastage_test_diagnostics)
    endif()
    if(NOT PERASTAGE_TEST_TARGET STREQUAL "perastage_test_path_utils" AND
       PERASTAGE_TEST_SOURCES AND
       ("../viewer3d/gdtfloader.cpp
               ../core/runtime_storage.cpp" IN_LIST PERASTAGE_TEST_SOURCES OR
        "../viewer3d/loader3ds.cpp" IN_LIST PERASTAGE_TEST_SOURCES OR
        "../viewer3d/loaderglb.cpp" IN_LIST PERASTAGE_TEST_SOURCES))
        target_link_libraries(${PERASTAGE_TEST_TARGET} PRIVATE perastage_test_path_utils)
    endif()
    if(NOT PERASTAGE_TEST_TARGET STREQUAL "perastage_test_gdtf_archive_reader" AND
       PERASTAGE_TEST_SOURCES AND
       "../viewer3d/gdtfloader.cpp
               ../core/runtime_storage.cpp" IN_LIST PERASTAGE_TEST_SOURCES)
        target_link_libraries(${PERASTAGE_TEST_TARGET} PRIVATE perastage_test_gdtf_archive_reader)
    endif()
endforeach()

add_executable(picking_coordinate_utils_test
               picking_coordinate_utils_test.cpp
               ../viewer3d/picking/picking_coordinate_utils.cpp)
target_include_directories(picking_coordinate_utils_test PRIVATE ../viewer3d/picking ../viewer3d ../core ../models)
add_test(NAME PickingCoordinateUtils COMMAND picking_coordinate_utils_test)

add_executable(pick_mesh_validation_test
               pick_mesh_validation_test.cpp
               ../viewer3d/render/pick_mesh_validation.cpp)
target_include_directories(pick_mesh_validation_test PRIVATE
                           ../viewer3d
                           ../viewer3d/render)
add_test(NAME PickMeshValidation COMMAND pick_mesh_validation_test)

add_executable(mvr_xchange_protocol_test
    mvr_xchange_protocol_test.cpp
    mvr_xchange_reliability_test.cpp
    ../mvr/xchange/mvr_xchange_commit.cpp
    ../mvr/xchange/mvr_xchange_dns_names.cpp
    ../mvr/xchange/mvr_xchange_message.cpp
    ../mvr/xchange/mvr_xchange_mdns_cache.cpp
    ../mvr/xchange/mvr_xchange_mdns_discovery.cpp
    ../mvr/xchange/mvr_xchange_network_interfaces.cpp
    ../mvr/xchange/mvr_xchange_station_registry.cpp
    ../mvr/xchange/mvr_xchange_packet.cpp
    ../mvr/xchange/mvr_xchange_publication_policy.cpp
    ../mvr/xchange/mvr_xchange_tcp_client.cpp
    ../mvr/xchange/mvr_xchange_transport.cpp
    ../mvr/xchange/mvr_xchange_tcp_server.cpp
)
target_include_directories(mvr_xchange_protocol_test PRIVATE ${CMAKE_SOURCE_DIR}/mvr ${CMAKE_SOURCE_DIR}/third_party)
if(WIN32)
    target_link_libraries(mvr_xchange_protocol_test PRIVATE iphlpapi ws2_32)
endif()
add_test(NAME MvrXchangeProtocol COMMAND mvr_xchange_protocol_test)
set_tests_properties(MvrXchangeProtocol PROPERTIES TIMEOUT 30)

add_executable(layer_service_utf8_test layer_service_utf8_test.cpp
               ../core/layer_service.cpp
               ../core/utf8_utils.cpp
               ../models/layer.cpp
               configmanager_layoutmanager_stub.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp)
target_include_directories(layer_service_utf8_test PRIVATE ../core ../models)
target_link_libraries(layer_service_utf8_test PRIVATE ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME LayerServiceUtf8 COMMAND layer_service_utf8_test)


add_executable(dictionary_reset_transaction_test
               dictionary_reset_transaction_test.cpp
               mvr_io_stubs.cpp
               ../core/active_dictionary_storage.cpp
               ../core/configmanager.cpp
               ../core/configservices.cpp
               ../core/dictionary_reset_service.cpp
               ../core/file_import_utils.cpp
               ../core/filesystem_path_utils.cpp
               ../core/fixture_gdtf_derivative_contract.cpp
               ../core/gdtfdictionary.cpp
               ../core/layouts/LayoutManager.cpp
               ../core/layouts/LayoutImageResourceRegistry.cpp
               ../core/layouts/LayoutDefaultsLoader.cpp
               ../core/layouts/LayoutCollection.cpp
               ../core/layouts/LayoutTemplateSerializer.cpp
               ../core/layouts/LayoutTemplatePackageService.cpp
               ../core/projectutils.cpp
               ../core/runtime_storage.cpp
               ../core/library/library_bootstrap.cpp
               ../core/logger.cpp
               ../core/trussdictionary.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp)
target_include_directories(dictionary_reset_transaction_test PRIVATE
                           . ../core ../models ../third_party)
target_link_libraries(dictionary_reset_transaction_test PRIVATE
                      perastage_test_required_fixture_svg
                      ${wxWidgets_LIBRARIES}
                      tinyxml2::tinyxml2)
add_test(NAME DictionaryResetTransaction COMMAND dictionary_reset_transaction_test)

add_executable(dictionary_duplicate_test
               dictionary_duplicate_test.cpp
               ../core/dictionary_duplicate.cpp
               ../core/active_dictionary_storage.cpp
               ../core/file_import_utils.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(dictionary_duplicate_test PRIVATE ../core ../third_party)
add_test(NAME DictionaryDuplicate COMMAND dictionary_duplicate_test)

add_executable(active_dictionary_storage_test active_dictionary_storage_test.cpp)
target_include_directories(active_dictionary_storage_test PRIVATE ../core ../third_party)
target_link_libraries(active_dictionary_storage_test PRIVATE perastage_test_active_dictionary_storage)
add_test(NAME ActiveDictionaryStorage COMMAND active_dictionary_storage_test)

add_executable(dictionary_snapshot_service_test
               dictionary_snapshot_service_test.cpp
               ../core/dictionary_snapshot_service.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(dictionary_snapshot_service_test PRIVATE
                           ../core ../third_party)
add_test(NAME DictionarySnapshotService COMMAND dictionary_snapshot_service_test)

add_executable(gdtf_share_security_test
               gdtf_share_security_test.cpp
               ../core/gdtfnet.cpp
               ../core/utf8_utils.cpp
               ../core/credentialstore.cpp
               ../core/simplecrypt.cpp
               ../core/apppaths.cpp
               configmanager_layoutmanager_stub.cpp
               ../core/filesystem_path_utils.cpp
               ../core/logger.cpp
               ../core/diagnostics/DiagnosticLogger.cpp
               ../core/diagnostics/DiagnosticPaths.cpp)
target_include_directories(gdtf_share_security_test PRIVATE ../core ../third_party)
target_link_libraries(gdtf_share_security_test PRIVATE ${wxWidgets_LIBRARIES} CURL::libcurl)
add_test(NAME GdtfShareSecurity COMMAND gdtf_share_security_test)
set_tests_properties(GdtfShareSecurity PROPERTIES LABELS "gdtf-share;security;secure-store;release-gate")

add_executable(credential_store_native_roundtrip_test
               credential_store_native_roundtrip_test.cpp)
target_link_libraries(credential_store_native_roundtrip_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME CredentialStoreNativeRoundTrip COMMAND credential_store_native_roundtrip_test)
set_tests_properties(CredentialStoreNativeRoundTrip PROPERTIES
                     LABELS "gdtf-share;security;secure-store;release-gate"
                     SKIP_REGULAR_EXPRESSION "^SKIP:")

add_executable(stable_dataview_identity_index_test stable_dataview_identity_index_test.cpp
               ../gui/stable_dataview_identity_index.cpp)
target_include_directories(stable_dataview_identity_index_test PRIVATE ../gui)
add_test(NAME StableDataViewIdentityIndex COMMAND stable_dataview_identity_index_test)

add_executable(table_identity_safety_test table_identity_safety_test.cpp
               support/outline_icon_resources_stub.cpp
               ../gui/fixturetable/fixture_table_parser.cpp
               ../gui/stable_dataview_identity_index.cpp ../gui/scene_table_columns.cpp
               ../gui/table_native_presentation.cpp ../gui/dataview_edit_commit.cpp
               ../gui/localized_unit_labels.cpp
               ../core/units/units.cpp)
target_include_directories(table_identity_safety_test PRIVATE ../gui ../core ../models)
target_compile_definitions(table_identity_safety_test PRIVATE
                           PERASTAGE_TEST_OUTLINE_RESOURCE_ROOT="${CMAKE_SOURCE_DIR}/resources")
target_link_libraries(table_identity_safety_test PRIVATE perastage_scene_properties perastage_table_presentation ${wxWidgets_LIBRARIES})
if(UNIX AND NOT APPLE AND PERASTAGE_XVFB_RUN)
    add_test(NAME TableIdentitySafety COMMAND "${PERASTAGE_XVFB_RUN}" -a "$<TARGET_FILE:table_identity_safety_test>")
else()
    add_test(NAME TableIdentitySafety COMMAND table_identity_safety_test)
endif()
set_library_env(TableIdentitySafety)
set_tests_properties(TableIdentitySafety PROPERTIES SKIP_RETURN_CODE 77)

add_executable(uuidutils_rfc4122_test uuidutils_rfc4122_test.cpp)
target_include_directories(uuidutils_rfc4122_test PRIVATE ../core)
add_test(NAME UuidUtilsRfc4122 COMMAND uuidutils_rfc4122_test)

add_executable(mvr_identity_recovery_test mvr_identity_recovery_test.cpp
               ../core/mvr_identity_recovery.cpp)
target_include_directories(mvr_identity_recovery_test PRIVATE ../core ../models)
add_test(NAME MvrIdentityRecovery COMMAND mvr_identity_recovery_test)
set_perastage_test_labels(MvrIdentityRecovery LAYER perastage-extension DOMAINS mvr project)

# Supplies the shared UUID implementation to every standalone test executable.
get_property(perastage_test_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(perastage_test_target IN LISTS perastage_test_targets)
    get_target_property(perastage_test_target_type ${perastage_test_target} TYPE)
    if(perastage_test_target_type STREQUAL "EXECUTABLE")
        target_link_libraries(${perastage_test_target} PRIVATE perastage_uuid)
    endif()
endforeach()

add_executable(selection_drag_math_test
               selection_drag_math_test.cpp
               ../viewer3d/interaction/selection_drag_math.cpp)
target_include_directories(selection_drag_math_test PRIVATE
                           ../viewer3d/interaction)
add_test(NAME SelectionDragMath COMMAND selection_drag_math_test)

add_executable(viewer3d_interaction_policy_test
               viewer3d_interaction_policy_test.cpp
               ../viewer3d/interaction/navigation_interaction_policy.cpp
               ../viewer3d/interaction/selection_drag_activation.cpp
               ../viewer3d/interaction/selection_interaction_policy.cpp)
target_include_directories(viewer3d_interaction_policy_test PRIVATE
                           ../viewer3d/interaction)
add_test(NAME Viewer3DInteractionPolicy COMMAND viewer3d_interaction_policy_test)

add_executable(interactive_frame_policy_test
               interactive_frame_policy_test.cpp
               ../viewer_common/interactive_frame_policy.cpp)
target_include_directories(interactive_frame_policy_test PRIVATE ../viewer_common)
add_test(NAME InteractiveFramePolicy COMMAND interactive_frame_policy_test)

add_executable(viewer2d_interaction_session_test
               viewer2d_interaction_session_test.cpp
               ../viewer2d/interaction/viewer2d_interaction_session.cpp)
target_include_directories(viewer2d_interaction_session_test PRIVATE
                           ../viewer2d/interaction ../viewer_common)
add_test(NAME Viewer2DInteractionSession COMMAND viewer2d_interaction_session_test)

add_executable(mouse_capture_ownership_state_test
               mouse_capture_ownership_state_test.cpp)
target_include_directories(mouse_capture_ownership_state_test PRIVATE
                           ${CMAKE_CURRENT_SOURCE_DIR}/../gui)
add_test(NAME MouseCaptureOwnershipState COMMAND mouse_capture_ownership_state_test)

add_executable(viewer2d_navigation_policy_test
               viewer2d_navigation_policy_test.cpp
               ../viewer2d/interaction/viewer2d_navigation_policy.cpp
               ../viewer2d/viewer2d_coordinate_math.cpp)
target_include_directories(viewer2d_navigation_policy_test PRIVATE
                           ../viewer2d/interaction)
add_test(NAME Viewer2DNavigationPolicy COMMAND viewer2d_navigation_policy_test)

add_executable(viewer2d_interaction_scope_policy_test
               viewer2d_interaction_scope_policy_test.cpp
               ../viewer2d/interaction/viewer2d_interaction_scope_policy.cpp)
target_include_directories(viewer2d_interaction_scope_policy_test PRIVATE
                           ../viewer2d/interaction)
add_test(NAME Viewer2DInteractionScopePolicy
         COMMAND viewer2d_interaction_scope_policy_test)

add_executable(viewer2d_selection_policy_test
               viewer2d_selection_policy_test.cpp
               ../viewer2d/interaction/viewer2d_selection_policy.cpp)
target_include_directories(viewer2d_selection_policy_test PRIVATE
                           ../viewer2d/interaction)
add_test(NAME Viewer2DSelectionPolicy COMMAND viewer2d_selection_policy_test)

add_executable(viewer2d_placement_session_test
               viewer2d_placement_session_test.cpp
               ../viewer2d/interaction/viewer2d_placement_session.cpp)
target_include_directories(viewer2d_placement_session_test PRIVATE
                           ../viewer2d/interaction ../models)
add_test(NAME Viewer2DPlacementSession COMMAND viewer2d_placement_session_test)

add_executable(viewer2d_line_point_selection_session_test
               viewer2d_line_point_selection_session_test.cpp
               ../viewer2d/interaction/viewer2d_line_point_selection_session.cpp)
target_include_directories(viewer2d_line_point_selection_session_test PRIVATE
                           ../viewer2d/interaction)
add_test(NAME Viewer2DLinePointSelectionSession
         COMMAND viewer2d_line_point_selection_session_test)

add_executable(viewer2d_runtime_state_test
               viewer2d_runtime_state_test.cpp
               ../viewer2d/interaction/viewer2d_runtime_state.cpp)
target_include_directories(viewer2d_runtime_state_test PRIVATE
                           ../viewer2d/interaction)
add_test(NAME Viewer2DRuntimeState COMMAND viewer2d_runtime_state_test)

add_executable(viewer3d_runtime_policy_test
               viewer3d_runtime_policy_test.cpp
               ../viewer3d/interaction/viewer_runtime_policy.cpp)
target_include_directories(viewer3d_runtime_policy_test PRIVATE
                           ../viewer3d/interaction ../viewer_common)
add_test(NAME Viewer3DRuntimePolicy COMMAND viewer3d_runtime_policy_test)

add_executable(viewer3d_tool_session_test
               viewer3d_tool_session_test.cpp
               ../viewer3d/interaction/selection_drag_session.cpp
               ../viewer3d/interaction/line_point_selection_session.cpp
               ../viewer3d/interaction/selection_drag_math.cpp
               ../models/continuous_placement_state.cpp
               ../viewer2d/viewer2d_measure_tool.cpp
               ../viewer2d/viewer2d_coordinate_math.cpp)
target_include_directories(viewer3d_tool_session_test PRIVATE
                           ../viewer3d/interaction ../viewer3d ../viewer2d
                           ../core ../models)
add_test(NAME Viewer3DToolSession COMMAND viewer3d_tool_session_test)

add_executable(viewer3d_scene_selection_policy_test
               viewer3d_scene_selection_policy_test.cpp
               ../viewer3d/interaction/scene_selection_policy.cpp
               ../viewer3d/interaction/selection_interaction_policy.cpp
               ../core/scene_grouping.cpp
               ../core/scene_node_operations.cpp
               ../models/mvrscene.cpp)
target_include_directories(viewer3d_scene_selection_policy_test PRIVATE
                           ../viewer3d/interaction ../core ../models)
target_link_libraries(viewer3d_scene_selection_policy_test PRIVATE
                      perastage_uuid)
add_test(NAME Viewer3DSceneSelectionPolicy
         COMMAND viewer3d_scene_selection_policy_test)

add_executable(viewer3d_context_menu_model_test
               viewer3d_context_menu_model_test.cpp
               ../viewer_common/context_menu_model.cpp)
target_include_directories(viewer3d_context_menu_model_test PRIVATE
                           ../viewer_common)
add_test(NAME Viewer3DContextMenuModel COMMAND viewer3d_context_menu_model_test)

add_executable(project_fixture_gdtf_consolidator_test
               project_fixture_gdtf_consolidator_test.cpp
               support/gdtf_test_fixture_builder.cpp
               ../core/fixture_gdtf_derivative_contract.cpp
               ../core/project_fixture_gdtf_consolidator.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(project_fixture_gdtf_consolidator_test PRIVATE
                           ../core ../models support)
target_link_libraries(project_fixture_gdtf_consolidator_test PRIVATE
                      perastage_project_fixture_symbols
                      perastage_test_required_fixture_svg
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_test_diagnostics)
add_test(NAME ProjectFixtureGdtfConsolidator
         COMMAND project_fixture_gdtf_consolidator_test)

add_executable(fixture_symbol_resolution_test
               fixture_symbol_resolution_test.cpp
               ../core/symbols/fixture_symbol_preview_model.cpp
               support/gdtf_test_fixture_builder.cpp
               ../core/symbols/fixture_symbol_availability.cpp
               ../core/symbols/fixture_symbol_svg_cache.cpp
               ../core/symbols/fixture_symbol_resource_revision.cpp
               ../core/filesystem_path_utils.cpp)
target_link_libraries(fixture_symbol_resolution_test PRIVATE
                      perastage_test_required_fixture_svg)
add_test(NAME FixtureSymbolResolution COMMAND fixture_symbol_resolution_test)
add_library(perastage_test_project_symbol_runtime STATIC
            ../core/symbols/project_fixture_symbol_runtime.cpp)
target_include_directories(perastage_test_project_symbol_runtime PUBLIC ../core ../models)
target_link_libraries(perastage_test_project_symbol_runtime PUBLIC
                     perastage_project_fixture_symbols perastage_test_required_fixture_svg)
foreach(project_symbol_consumer IN ITEMS fixture_symbol_source_test
        symbol_fixture_applier_gdtf_test fixture_symbol_resolution_test)
    target_link_libraries(${project_symbol_consumer} PRIVATE perastage_test_project_symbol_runtime)
endforeach()
add_executable(project_fixture_symbol_runtime_test
               project_fixture_symbol_runtime_test.cpp
               ../core/symbols/fixture_symbol_availability.cpp
               ../core/symbols/fixture_symbol_svg_cache.cpp
               ../core/symbols/fixture_symbol_resource_revision.cpp
               ../core/symbols/fixture_symbol_preview_model.cpp
               ../core/filesystem_path_utils.cpp)
target_include_directories(project_fixture_symbol_runtime_test PRIVATE ../viewer2d)
target_link_libraries(project_fixture_symbol_runtime_test PRIVATE
                     perastage_test_project_symbol_runtime)
add_test(NAME ProjectFixtureSymbolRuntime COMMAND project_fixture_symbol_runtime_test)

add_executable(project_fixture_symbol_read_context_test
               project_fixture_symbol_read_context_test.cpp)
target_link_libraries(project_fixture_symbol_read_context_test PRIVATE
                     perastage_test_project_symbol_runtime Threads::Threads)
add_test(NAME ProjectFixtureSymbolReadContext
         COMMAND project_fixture_symbol_read_context_test)
set_perastage_test_labels(ProjectFixtureSymbolReadContext
                         LAYER perastage-extension DOMAINS core symbols architecture)
set_perastage_test_labels(FixtureSymbolResolution
                         LAYER perastage-extension DOMAINS core gdtf symbols architecture)

add_executable(fixture_symbol_resource_contract_header_compile_test
               fixture_symbol_resource_contract_header_compile_test.cpp
               ../core/symbols/fixture_symbol_resolution.cpp)
set_property(TARGET fixture_symbol_resource_contract_header_compile_test
             PROPERTY INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/core")
add_test(NAME FixtureSymbolResourceContractHeaderCompile
         COMMAND fixture_symbol_resource_contract_header_compile_test)
set_perastage_test_labels(FixtureSymbolResourceContractHeaderCompile
                         LAYER standard-strict DOMAINS gdtf architecture)

add_executable(perastage_svg_hole_test
               perastage_svg_hole_test.cpp
               support/gdtf_test_fixture_builder.cpp
               ../core/symbols/Symbol2DSvg.cpp)
target_include_directories(perastage_svg_hole_test PRIVATE ../core support)
target_link_libraries(perastage_svg_hole_test PRIVATE
                      perastage_test_required_fixture_svg)
add_test(NAME PerastageSvgHoleSemantics COMMAND perastage_svg_hole_test)
set_perastage_test_labels(PerastageSvgHoleSemantics
                         LAYER perastage-extension DOMAINS gdtf symbols)
add_bash_policy_test(SymbolSvgSerializationBoundary
                     ${CMAKE_CURRENT_SOURCE_DIR}/check_symbol_svg_serialization_boundary.sh
                     LABELS "symbols;architecture")

add_executable(fixture_symbol_resource_contract_test
               fixture_symbol_resource_contract_test.cpp
               support/gdtf_test_fixture_builder.cpp)
target_include_directories(fixture_symbol_resource_contract_test PRIVATE
                           ../core support)
target_link_libraries(fixture_symbol_resource_contract_test PRIVATE
                      perastage_test_required_fixture_svg)
foreach(resource_layer standard generated legacy recovery)
    add_test(NAME FixtureSymbolResourceContract.${resource_layer}
             COMMAND fixture_symbol_resource_contract_test ${resource_layer})
endforeach()
set_perastage_test_labels(FixtureSymbolResourceContract.standard
                         LAYER standard-strict DOMAINS gdtf symbols)
set_perastage_test_labels(FixtureSymbolResourceContract.generated
                         LAYER perastage-extension DOMAINS gdtf symbols)
set_perastage_test_labels(FixtureSymbolResourceContract.legacy
                         LAYER legacy-compatibility DOMAINS gdtf symbols)
set_perastage_test_labels(FixtureSymbolResourceContract.recovery
                         LAYER tolerant-recovery DOMAINS gdtf symbols)

add_executable(fixture_gdtf_derivative_contract_test
               fixture_gdtf_derivative_contract_test.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               ../core/fixture_gdtf_derivative_contract.cpp
               ../core/fixture_gdtf_derivative_publication.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp)
target_include_directories(fixture_gdtf_derivative_contract_test PRIVATE
                           ../core support)
target_link_libraries(fixture_gdtf_derivative_contract_test PRIVATE
                      perastage_test_required_fixture_svg
                      perastage_inspection_validation perastage_uuid
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME FixtureGdtfDerivativeContract
         COMMAND fixture_gdtf_derivative_contract_test)
target_link_libraries(fixture_gdtf_derivative_contract_test PRIVATE
                      perastage_gdtf_publication_resources)

add_executable(standard_gdtf_completion_test
               standard_gdtf_completion_test.cpp
               support/gdtf_test_fixture_builder.cpp
               ../core/symbols/standard_gdtf_svg.cpp
               ../core/symbols/standard_gdtf_completion.cpp
               ../core/symbols/Symbol2DSvg.cpp
               ../core/fixture_gdtf_derivative_contract.cpp
               ../core/fixture_gdtf_derivative_publication.cpp
               ../core/gdtf_canonicalizer.cpp)
target_include_directories(standard_gdtf_completion_test PRIVATE ../core support)
target_link_libraries(standard_gdtf_completion_test PRIVATE
                      perastage_test_required_fixture_svg
                      perastage_gdtf_publication_resources
                      perastage_inspection_validation perastage_uuid
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME StandardGdtfSvgCompletion COMMAND standard_gdtf_completion_test)
set_perastage_test_labels(StandardGdtfSvgCompletion
                         LAYER standard-strict DOMAINS core gdtf symbols zip)

add_executable(fixture_symbol_preparation_coordinator_test
               fixture_symbol_preparation_coordinator_test.cpp
               ../core/symbols/fixture_symbol_preparation_coordinator.cpp)
target_include_directories(fixture_symbol_preparation_coordinator_test PRIVATE
                           ../core)
add_test(NAME FixtureSymbolPreparationCoordinator
         COMMAND fixture_symbol_preparation_coordinator_test)

add_executable(scene_replacement_lifecycle_test
               scene_replacement_lifecycle_test.cpp)
target_include_directories(scene_replacement_lifecycle_test PRIVATE ../gui)
add_test(NAME SceneReplacementLifecycle
         COMMAND scene_replacement_lifecycle_test)

add_executable(fixture_symbol_preparation_requests_test
               fixture_symbol_preparation_requests_test.cpp
               ../core/symbols/fixture_symbol_preparation_requests.cpp)
target_include_directories(fixture_symbol_preparation_requests_test PRIVATE
                           ../core)
add_test(NAME FixtureSymbolPreparationRequests
         COMMAND fixture_symbol_preparation_requests_test)

add_executable(scoped_single_model_capture_scene_test
               scoped_single_model_capture_scene_test.cpp
               configmanager_layoutmanager_stub.cpp
               ../gui/tools/scoped_single_model_capture_scene.cpp)
target_include_directories(scoped_single_model_capture_scene_test PRIVATE
                           ../core ../models ../gui ../viewer3d)
target_link_libraries(scoped_single_model_capture_scene_test PRIVATE
                      ${wxWidgets_LIBRARIES})
add_test(NAME ScopedSingleModelCaptureScene
         COMMAND scoped_single_model_capture_scene_test)

add_executable(resource_reference_bounds_regression_test
               resource_reference_bounds_regression_test.cpp
               configmanager_layoutmanager_stub.cpp
               resource_sync_key_stub.cpp
               ../viewer3d/culling/bounds_cache_system.cpp
               ../viewer3d/culling/primitive_bounds_utils.cpp
               ../viewer3d/meshprimitives.cpp)
target_include_directories(resource_reference_bounds_regression_test PRIVATE
                           ../core ../models ../gui ../viewer3d
                           ../viewer3d/culling ../viewer3d/resources)
target_link_libraries(resource_reference_bounds_regression_test PRIVATE
                      ${wxWidgets_LIBRARIES} perastage_test_diagnostics)
add_test(NAME ResourceReferenceCacheKeyEquivalence
         COMMAND resource_reference_bounds_regression_test)
add_test(NAME BoundsCacheResolvedGdtfReferenceKeyRegression
         COMMAND resource_reference_bounds_regression_test)

add_executable(viewer2d_bounds_fit_test viewer2d_bounds_fit_test.cpp
               ../viewer2d/viewer2dviewfit.cpp)
target_include_directories(viewer2d_bounds_fit_test PRIVATE
                           ../models ../viewer2d ../viewer3d
                           ../viewer3d/interfaces)
add_test(NAME Viewer2DFallbackFitDiagnosis COMMAND viewer2d_bounds_fit_test)
add_test(NAME Viewer2DExplicitBoundsFitParity COMMAND viewer2d_bounds_fit_test)
add_test(NAME Viewer2DAsymmetricProjectionFit COMMAND viewer2d_bounds_fit_test)
add_test(NAME QuantumWashKnownGoodFitRegression COMMAND viewer2d_bounds_fit_test)
add_test(NAME FixtureSymbolInstanceTransformIndependence
         COMMAND scoped_single_model_capture_scene_test)
add_test(NAME FixtureSymbolRepresentativeUuidIndependence
         COMMAND scoped_single_model_capture_scene_test)
add_test(NAME ProjectReplacementFixtureSymbolParity
         COMMAND scoped_single_model_capture_scene_test)

add_executable(fixture_geometry_bounds_test
               fixture_geometry_bounds_test.cpp
               ../gui/tools/fixture_geometry_bounds.cpp)
target_include_directories(fixture_geometry_bounds_test BEFORE PRIVATE
                           ../viewer3d)
target_include_directories(fixture_geometry_bounds_test PRIVATE
                           ../gui ../models)
add_test(NAME FixtureGeometryBounds COMMAND fixture_geometry_bounds_test)
add_test(NAME FixtureGeometryBoundsRendererUnitParity
         COMMAND fixture_geometry_bounds_test)
add_test(NAME FixtureGeometryBoundsTranslatedChild
         COMMAND fixture_geometry_bounds_test)

add_executable(colorful_dataview_store_bounds_test
               colorful_dataview_store_bounds_test.cpp)
target_include_directories(colorful_dataview_store_bounds_test PRIVATE ../gui)
target_link_libraries(colorful_dataview_store_bounds_test PRIVATE
    perastage_table_schema
                      ${wxWidgets_LIBRARIES})
add_test(NAME ColorfulDataViewStoreBounds
         COMMAND colorful_dataview_store_bounds_test)

add_executable(rider_fixture_resolution_model_test
               rider_fixture_resolution_model_test.cpp
               ../gui/rider_fixture_resolution_model.cpp
               ../core/rider_fixture_resolution.cpp
               ../mvr/gdtf_catalog_matcher.cpp
    ../mvr/gdtf_candidate_ranking.cpp)
target_include_directories(rider_fixture_resolution_model_test PRIVATE
                           ../gui ../core ../mvr ../third_party)
target_link_libraries(rider_fixture_resolution_model_test PRIVATE
                      ${wxWidgets_LIBRARIES})
add_test(NAME RiderFixtureResolutionModel
         COMMAND rider_fixture_resolution_model_test)

add_executable(gdtf_download_filename_test
               gdtf_download_filename_test.cpp
               ../core/gdtf_download_filename.cpp)
target_include_directories(gdtf_download_filename_test PRIVATE ../core)
add_test(NAME GdtfDownloadFilename COMMAND gdtf_download_filename_test)

# Reuse the production mesh parsers in every standalone test that owns truss loading/building.
get_property(perastage_geometry_test_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(perastage_geometry_target IN LISTS perastage_geometry_test_targets)
    get_target_property(perastage_geometry_sources ${perastage_geometry_target} SOURCES)
    if(perastage_geometry_sources AND
       ("../core/trussloader.cpp" IN_LIST perastage_geometry_sources OR
        "../core/truss_gdtf_builder.cpp" IN_LIST perastage_geometry_sources))
        if(NOT "../core/geometry_bounds_resolver.cpp" IN_LIST perastage_geometry_sources)
            target_sources(${perastage_geometry_target} PRIVATE
                           ../core/geometry_bounds_resolver.cpp
                           ../viewer3d/loader3ds.cpp
                           ../viewer3d/loaderglb.cpp)
        endif()
        if(NOT "../core/truss_dimension_resolution.cpp" IN_LIST perastage_geometry_sources)
            target_sources(${perastage_geometry_target} PRIVATE
                           ../core/truss_dimension_resolution.cpp)
        endif()
        target_include_directories(${perastage_geometry_target} PRIVATE ../viewer3d)
    endif()
endforeach()

# Verifies that the MVR scene-node reader header compiles without importer context.
add_executable(mvr_scene_node_reader_header_compile_test
               mvr_scene_node_reader_header_compile_test.cpp)
target_include_directories(mvr_scene_node_reader_header_compile_test PRIVATE
                           ../mvr ../core ../models ../third_party)
add_test(NAME MvrSceneNodeReaderHeaderCompile
         COMMAND mvr_scene_node_reader_header_compile_test)
set_perastage_test_labels(MvrSceneNodeReaderHeaderCompile
                          LAYER standard-strict DOMAINS mvr architecture)

add_executable(mvr_export_preparation_test
               mvr_export_preparation_test.cpp
               ../mvr/mvr_export_preparation.cpp
               ../core/mvr_identity_recovery.cpp
               ../core/scene_transform_integrity.cpp
               ../core/uuidutils.cpp)
target_include_directories(mvr_export_preparation_test PRIVATE
                           ../mvr ../core ../models)
target_link_libraries(mvr_export_preparation_test PRIVATE ${wxWidgets_LIBRARIES} perastage_mvr_read)
add_test(NAME MvrExportPreparation COMMAND mvr_export_preparation_test)
set_perastage_test_labels(MvrExportPreparation
                          LAYER standard-strict DOMAINS mvr architecture)

add_bash_policy_test(MvrSymdefOwnership
                     ${CMAKE_SOURCE_DIR}/tests/check_mvr_symdef_ownership.sh
                     LABELS standard-strict mvr architecture policy)

add_executable(mvr_symdef_preservation_test mvr_symdef_preservation_test.cpp
               support/gdtf_test_fixture_builder.cpp)
target_include_directories(mvr_symdef_preservation_test PRIVATE . support)
target_link_libraries(mvr_symdef_preservation_test PRIVATE perastage_mvr_read tinyxml2::tinyxml2)
add_test(NAME MvrSymdefPreservation COMMAND mvr_symdef_preservation_test)
set_library_env(MvrSymdefPreservation)
set_perastage_test_labels(MvrSymdefPreservation LAYER standard-strict DOMAINS mvr)

add_executable(mvr_class_preservation_test mvr_class_preservation_test.cpp)
target_link_libraries(mvr_class_preservation_test PRIVATE perastage_mvr_read tinyxml2::tinyxml2)
add_test(NAME MvrClassPreservation COMMAND mvr_class_preservation_test)
set_perastage_test_labels(MvrClassPreservation LAYER standard-strict DOMAINS mvr)

add_executable(mvr_standard_preservation_test mvr_standard_preservation_test.cpp)
target_link_libraries(mvr_standard_preservation_test PRIVATE perastage_mvr_read tinyxml2::tinyxml2)
add_test(NAME MvrStandardPreservation COMMAND mvr_standard_preservation_test)
set_perastage_test_labels(MvrStandardPreservation LAYER standard-strict DOMAINS mvr core)

add_executable(mvr_export_preparation_header_compile_test
               mvr_export_preparation_header_compile_test.cpp)
target_include_directories(mvr_export_preparation_header_compile_test PRIVATE
                           ../mvr ../models)
add_test(NAME MvrExportPreparationHeaderCompile
         COMMAND mvr_export_preparation_header_compile_test)
set_perastage_test_labels(MvrExportPreparationHeaderCompile
                          LAYER standard-strict DOMAINS mvr architecture)

add_bash_policy_test(MvrExportPreparationBoundary
                     ${CMAKE_SOURCE_DIR}/tests/check_mvr_export_preparation_boundary.sh
                     LABELS standard-strict mvr architecture policy)

add_executable(mvr_xml_serialization_test
               mvr_xml_serialization_test.cpp
               ../mvr/mvr_xml_document_writer.cpp
               ../mvr/mvr_xml_extension_writer.cpp
               ../mvr/mvr_xml_scene_object_writer.cpp
               ../core/uuidutils.cpp)
target_include_directories(mvr_xml_serialization_test PRIVATE
                           ../mvr ../core ../models ../third_party)
target_link_libraries(mvr_xml_serialization_test PRIVATE perastage_mvr_read tinyxml2::tinyxml2)
add_test(NAME MvrXmlSerialization COMMAND mvr_xml_serialization_test)
set_perastage_test_labels(MvrXmlSerialization
                          LAYER standard-strict DOMAINS mvr architecture)

add_executable(mvr_xml_serialization_header_compile_test
               mvr_xml_serialization_header_compile_test.cpp)
target_include_directories(mvr_xml_serialization_header_compile_test PRIVATE
                           ../mvr ../models)
add_test(NAME MvrXmlSerializationHeaderCompile
         COMMAND mvr_xml_serialization_header_compile_test)
set_perastage_test_labels(MvrXmlSerializationHeaderCompile
                          LAYER standard-strict DOMAINS mvr architecture)

add_bash_policy_test(MvrXmlSerializationBoundary
                     ${CMAKE_SOURCE_DIR}/tests/check_mvr_xml_serialization_boundary.sh
                     LABELS standard-strict mvr architecture policy)

add_executable(mvr_export_resource_collection_header_compile_test
               mvr_export_resource_collection_header_compile_test.cpp)
target_include_directories(mvr_export_resource_collection_header_compile_test PRIVATE
                           ../mvr ../core)
add_test(NAME MvrExportResourceCollectionHeaderCompile
         COMMAND mvr_export_resource_collection_header_compile_test)
set_perastage_test_labels(MvrExportResourceCollectionHeaderCompile
                          LAYER standard-strict DOMAINS mvr architecture)

add_executable(mvr_export_resource_collection_test
               mvr_export_resource_collection_test.cpp
               support/gdtf_test_fixture_builder.cpp
               build_info_stub.cpp
               configmanager_layoutmanager_stub.cpp
               ../mvr/mvr_export_resource_collection.cpp
               ../mvr/mvr_export_gdtf_resources.cpp
               ../mvr/primitive_model_resources.cpp
               ../core/filesystem_path_utils.cpp
               ../core/runtime_storage.cpp
               ../core/gdtf_canonicalizer.cpp
               ../core/gdtf_mutation_audit.cpp
               ../core/gdtfdictionary.cpp
               ../core/gdtf_fixture_category.cpp
               ../core/wx_path_utils.cpp
               ../core/fixture_gdtf_derivative_contract.cpp
               ../models/mvrscene.cpp
               ../models/fixture.cpp
               ../models/truss.cpp
               ../models/sceneobject.cpp
               ../models/layer.cpp)
target_include_directories(mvr_export_resource_collection_test PRIVATE
                           . ../mvr ../core ../models ../third_party)
target_link_libraries(mvr_export_resource_collection_test PRIVATE perastage_mvr_read
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2
                      perastage_test_diagnostics
                      perastage_test_required_fixture_svg)
add_test(NAME MvrExportResourceCollection
         COMMAND mvr_export_resource_collection_test)
set_perastage_test_labels(MvrExportResourceCollection
                          LAYER standard-strict DOMAINS mvr gdtf resources)

add_executable(mvr_export_archive_writer_header_compile_test
               mvr_export_archive_writer_header_compile_test.cpp)
target_include_directories(mvr_export_archive_writer_header_compile_test PRIVATE
                           ../mvr)
add_test(NAME MvrExportArchiveWriterHeaderCompile
         COMMAND mvr_export_archive_writer_header_compile_test)
set_perastage_test_labels(MvrExportArchiveWriterHeaderCompile
                          LAYER standard-strict DOMAINS mvr architecture)

add_executable(mvr_export_archive_writer_test
               mvr_export_archive_writer_test.cpp
               ../mvr/mvr_export_archive_writer.cpp)
target_include_directories(mvr_export_archive_writer_test PRIVATE ../mvr ../core)
target_link_libraries(mvr_export_archive_writer_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME MvrExportArchiveWriter COMMAND mvr_export_archive_writer_test)
set_perastage_test_labels(MvrExportArchiveWriter
                          LAYER standard-strict DOMAINS mvr zip architecture)

# Importer characterization consumers reuse the single production MVR read owner.
foreach(mvr_read_consumer
        save_load_roundtrip_test
        mvr_focus_integrity_test
        mvr_class_integrity_test
        mvr_symdef_integrity_test
        mvr_layer_matrix_test
        mvr_fixture_addresses_test
        mvr_identifier_integrity_test
        mvr_project_fixture_metadata_contracts_test
        project_support_userdata_roundtrip_test
        rider_truss_dictionary_normalization_test
        mvr_dmx_address_test
        mvr_support_userdata_roundtrip_test
        mvr_perastage_metadata_recovery_test
        mvr_layer_appearance_userdata_test
        mvr_fixture_category_roundtrip_test
        mvr_sceneobject_symbol_identity_test
        mvr_truss_roundtrip_structure_test
        position_tool_panel_test
        mvr_exporter_compliance_test
        mvr_importer_archive_characterization_test
        rider_save_roundtrip_test
        symbol_fixture_applier_gdtf_test
        mvr_patched_gdtf_export_test)
    target_link_libraries(${mvr_read_consumer} PRIVATE
                          perastage_mvr_read
                          perastage_mvr_import_application_read)
endforeach()

# Supplies the new publication dependency only to standalone dictionary consumers.
set(PERASTAGE_GDTF_DICTIONARY_PUBLICATION_TEST_TARGETS
    project_preserved_fields_roundtrip_test
    gdtf_dictionary_color_roundtrip_test
    gdtf_dictionary_color_mode_propagation_test
    dictionary_seed_merge_backup_test
    active_dictionary_workflow_test
    save_load_roundtrip_test
    mvr_focus_integrity_test
    mvr_class_integrity_test
    mvr_symdef_integrity_test
    mvr_layer_matrix_test
    mvr_fixture_addresses_test
    mvr_identifier_integrity_test
    mvr_project_fixture_metadata_contracts_test
    project_support_userdata_roundtrip_test
    rider_truss_dictionary_normalization_test
    mvr_dmx_address_test
    mvr_support_userdata_roundtrip_test
    mvr_perastage_metadata_recovery_test
    mvr_layer_appearance_userdata_test
    mvr_fixture_category_roundtrip_test
    mvr_sceneobject_symbol_identity_test
    mvr_truss_roundtrip_structure_test
    position_tool_panel_test
    mvr_exporter_compliance_test
    mvr_importer_archive_characterization_test
    rider_save_roundtrip_test
    symbol_fixture_applier_gdtf_test
    mvr_patched_gdtf_export_test
    dictionary_reset_transaction_test
    mvr_export_resource_collection_test)
foreach(PERASTAGE_DICTIONARY_TEST IN LISTS
        PERASTAGE_GDTF_DICTIONARY_PUBLICATION_TEST_TARGETS)
    get_target_property(PERASTAGE_DICTIONARY_TEST_SOURCES
                        ${PERASTAGE_DICTIONARY_TEST} SOURCES)
    if(NOT "../core/gdtfdictionary.cpp" IN_LIST PERASTAGE_DICTIONARY_TEST_SOURCES)
        message(FATAL_ERROR
                "${PERASTAGE_DICTIONARY_TEST} is not a GDTF dictionary consumer")
    endif()
    if(NOT "../core/fixture_gdtf_derivative_publication.cpp" IN_LIST
           PERASTAGE_DICTIONARY_TEST_SOURCES)
        target_sources(${PERASTAGE_DICTIONARY_TEST} PRIVATE
                       ../core/fixture_gdtf_derivative_publication.cpp)
    endif()
    if(NOT "../core/gdtf_canonicalizer.cpp" IN_LIST PERASTAGE_DICTIONARY_TEST_SOURCES)
        target_sources(${PERASTAGE_DICTIONARY_TEST} PRIVATE
                       ../core/gdtf_canonicalizer.cpp)
    endif()
    target_link_libraries(${PERASTAGE_DICTIONARY_TEST} PRIVATE perastage_uuid)
endforeach()

# Supplies the neutral production GDTF reader to direct-source exporter tests.
get_property(PERASTAGE_MVR_EXPORT_TEST_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(PERASTAGE_MVR_EXPORT_TEST IN LISTS PERASTAGE_MVR_EXPORT_TEST_TARGETS)
    get_target_property(PERASTAGE_MVR_EXPORT_TEST_SOURCES
                        ${PERASTAGE_MVR_EXPORT_TEST} SOURCES)
    if("../mvr/mvrexporter.cpp" IN_LIST PERASTAGE_MVR_EXPORT_TEST_SOURCES)
        target_link_libraries(${PERASTAGE_MVR_EXPORT_TEST} PRIVATE
                              perastage_gdtf_filename_policy
                              perastage_gdtf_read
                              perastage_layer_validation)
    endif()
endforeach()
foreach(PERASTAGE_MVR_ROUNDTRIP_CONSUMER IN ITEMS
        save_load_roundtrip_test
        mvr_focus_integrity_test
        mvr_class_integrity_test
        mvr_symdef_integrity_test
        mvr_layer_matrix_test
        mvr_fixture_addresses_test
        mvr_identifier_integrity_test
        mvr_importer_archive_characterization_test
        project_support_userdata_roundtrip_test
        truss_path_encoding_regression_test
        mvr_dmx_address_test
        mvr_support_userdata_roundtrip_test
        mvr_layer_appearance_userdata_test
        mvr_fixture_category_roundtrip_test
        mvr_truss_roundtrip_structure_test
        position_tool_panel_test
        mvr_exporter_compliance_test)
    target_link_libraries(${PERASTAGE_MVR_ROUNDTRIP_CONSUMER} PRIVATE
                          perastage_gdtf_filename_policy
                          perastage_gdtf_read
                          perastage_layer_validation)
endforeach()

# Supplies extracted neutral helpers to direct-source application service tests.
get_property(PERASTAGE_NEUTRAL_HELPER_TEST_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(PERASTAGE_NEUTRAL_HELPER_TEST IN LISTS PERASTAGE_NEUTRAL_HELPER_TEST_TARGETS)
    get_target_property(PERASTAGE_NEUTRAL_HELPER_TEST_SOURCES
                        ${PERASTAGE_NEUTRAL_HELPER_TEST} SOURCES)
    if("../core/configservices.cpp" IN_LIST PERASTAGE_NEUTRAL_HELPER_TEST_SOURCES)
        target_link_libraries(${PERASTAGE_NEUTRAL_HELPER_TEST} PRIVATE
                              perastage_project_fixture_symbols)
    endif()
    if("../core/configmanager.cpp" IN_LIST PERASTAGE_NEUTRAL_HELPER_TEST_SOURCES OR
       "$<TARGET_OBJECTS:perastage_test_rider_import_objects>" IN_LIST PERASTAGE_NEUTRAL_HELPER_TEST_SOURCES)
        target_link_libraries(${PERASTAGE_NEUTRAL_HELPER_TEST} PRIVATE
                              perastage_test_required_fixture_svg)
    endif()
    if("../core/gdtf_document_mutation.cpp" IN_LIST PERASTAGE_NEUTRAL_HELPER_TEST_SOURCES OR
       "$<TARGET_OBJECTS:perastage_test_gdtfloader_objects>" IN_LIST PERASTAGE_NEUTRAL_HELPER_TEST_SOURCES)
        target_link_libraries(${PERASTAGE_NEUTRAL_HELPER_TEST} PRIVATE
                              perastage_gdtf_publication_resources)
    endif()
    if("../core/gdtfdictionary.cpp" IN_LIST PERASTAGE_NEUTRAL_HELPER_TEST_SOURCES)
        target_link_libraries(${PERASTAGE_NEUTRAL_HELPER_TEST} PRIVATE
                              perastage_gdtf_filename_policy)
    endif()
    if("../core/layer_service.cpp" IN_LIST PERASTAGE_NEUTRAL_HELPER_TEST_SOURCES)
        target_link_libraries(${PERASTAGE_NEUTRAL_HELPER_TEST} PRIVATE
                              perastage_layer_validation)
    endif()
endforeach()


add_executable(model_detail_test model_detail_test.cpp
               ../viewer3d/resources/runtime_mesh_simplification.cpp
               ../viewer3d/resources/runtime_mesh_cache.cpp)
target_include_directories(model_detail_test PRIVATE ../core ../viewer3d)
target_link_libraries(model_detail_test PRIVATE meshoptimizer::meshoptimizer)
add_test(NAME ModelDetail COMMAND model_detail_test)
set_tests_properties(ModelDetail PROPERTIES LABELS "unit;viewer3d")

add_executable(viewer3d_rendering_preferences_panel_test
               viewer3d_rendering_preferences_panel_test.cpp
               ../gui/preferences/viewer3d_rendering_preferences_panel.cpp
               ../viewer3d/render/viewer3d_render_style.cpp)
target_include_directories(viewer3d_rendering_preferences_panel_test PRIVATE
                           ../gui ../core ../models ../viewer3d/render)
target_link_libraries(viewer3d_rendering_preferences_panel_test PRIVATE ${wxWidgets_LIBRARIES})
find_program(PERASTAGE_XVFB_RUN xvfb-run)
if(UNIX AND NOT APPLE AND PERASTAGE_XVFB_RUN)
  add_test(NAME Viewer3DRenderingPreferencesPanel
           COMMAND "${PERASTAGE_XVFB_RUN}" -a "$<TARGET_FILE:viewer3d_rendering_preferences_panel_test>")
else()
  add_test(NAME Viewer3DRenderingPreferencesPanel COMMAND viewer3d_rendering_preferences_panel_test)
endif()
set_tests_properties(Viewer3DRenderingPreferencesPanel PROPERTIES LABELS "gui;viewer3d")
if(BASH_EXECUTABLE)
  add_bash_policy_test(ModelDetailBoundary
                      ${CMAKE_CURRENT_SOURCE_DIR}/check_model_detail_boundary.sh
                      LABELS architecture viewer3d)
endif()
# Exercise the real dialog/pages while isolating OS vault and locale discovery.
add_executable(preferences_dialog_test
               preferences_dialog_test.cpp
               preferences_dialog_backend_stubs.cpp
               support/outline_icon_resources_stub.cpp
               ../core/localization/localization_manager.cpp
               localization_diagnostic_logger_stub.cpp
               ../gui/preferencesdialog.cpp
               ../gui/preferences/table_preferences_page.cpp
               ../gui/table_presentation_editor.cpp
               ../gui/table_presentation_preferences.cpp
               ../gui/table_presentation_controls.cpp
               ../gui/table_native_presentation.cpp
               ../gui/scene_table_columns.cpp
               ../gui/dataview_edit_commit.cpp
               ../gui/localized_unit_labels.cpp
               ../gui/preferences/preferences_page.cpp
               ../gui/preferences/language_preferences_page.cpp
               ../gui/preferences/units_preferences_page.cpp
               ../gui/preferences/updates_preferences_page.cpp
               ../gui/preferences/external_control_page.cpp ../core/mcp_installation.cpp
               ../gui/preferences/cache_preferences_page.cpp
               ../core/cache_paths.cpp
               ../core/cache_service.cpp ../core/cache_limits.cpp
               ../core/filesystem_path_utils.cpp
               ../gui/preferences/rider_import_preferences_page.cpp
               ../gui/preferences/viewer3d_preferences_page.cpp
               ../gui/preferences/selection_movement_preferences_page.cpp
               ../gui/preferences/focus_points_preferences_page.cpp
               ../gui/preferences/gdtf_preferences_page.cpp
               ../gui/preferences/mvr_preferences_page.cpp
               ../gui/preferences/viewer3d_rendering_preferences_panel.cpp
               ../gui/update/update_check_preferences.cpp
               ../gui/update/update_channel.cpp
               ../core/gdtf_mutation_policy.cpp
               ../core/localization/app_language.cpp
               ../core/units/units.cpp
               ../viewer3d/render/viewer3d_render_style.cpp)
add_test(NAME McpClientConfiguration
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/check_mcp_client_configuration.py"
                 "$<TARGET_FILE:preferences_dialog_test>")
target_include_directories(preferences_dialog_test PRIVATE
                           ../gui ../core ../models ../mvr ../viewer3d/render ../third_party)
target_link_libraries(preferences_dialog_test PRIVATE ${wxWidgets_LIBRARIES}
                       perastage_table_presentation perastage_scene_properties)
target_compile_definitions(preferences_dialog_test PRIVATE
                           PERASTAGE_TEST_OUTLINE_RESOURCE_ROOT="${CMAKE_SOURCE_DIR}/resources"
                           PERASTAGE_ENABLE_LOCALIZATION=$<BOOL:${PERASTAGE_ENABLE_LOCALIZATION}>)
if(UNIX AND NOT APPLE AND PERASTAGE_XVFB_RUN)
  add_test(NAME PreferencesDialog
           COMMAND "${PERASTAGE_XVFB_RUN}" -a "$<TARGET_FILE:preferences_dialog_test>")
else()
  add_test(NAME PreferencesDialog COMMAND preferences_dialog_test)
endif()
set_tests_properties(PreferencesDialog PROPERTIES LABELS "gui;preferences" TIMEOUT 60)
if(PERASTAGE_ENABLE_LOCALIZATION)
  add_dependencies(preferences_dialog_test perastage_translations)
  set_tests_properties(PreferencesDialog PROPERTIES
      ENVIRONMENT "PERASTAGE_LOCALE_ROOT=${PERASTAGE_GENERATED_LOCALE_DIR}")
endif()
if(BASH_EXECUTABLE)
  add_bash_policy_test(PreferencesPageBoundary
                      ${CMAKE_CURRENT_SOURCE_DIR}/check_preferences_page_boundary.sh
                      LABELS architecture gui)
endif()

# Guards the explicit dictionary publication dependency inventory against drift.
get_property(PERASTAGE_DECLARED_TEST_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(PERASTAGE_DECLARED_TEST IN LISTS PERASTAGE_DECLARED_TEST_TARGETS)
    get_target_property(PERASTAGE_DECLARED_TEST_SOURCES
                        ${PERASTAGE_DECLARED_TEST} SOURCES)
    if("../core/gdtfdictionary.cpp" IN_LIST PERASTAGE_DECLARED_TEST_SOURCES AND
       NOT PERASTAGE_DECLARED_TEST IN_LIST
           PERASTAGE_GDTF_DICTIONARY_PUBLICATION_TEST_TARGETS)
        message(FATAL_ERROR
                "${PERASTAGE_DECLARED_TEST} is missing dictionary publication dependencies")
    endif()
endforeach()

# Intentional derivative publication shares private-resource cleanup.
get_property(PERASTAGE_PUBLICATION_TEST_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(PERASTAGE_PUBLICATION_TEST_TARGET IN LISTS PERASTAGE_PUBLICATION_TEST_TARGETS)
    get_target_property(PERASTAGE_PUBLICATION_TEST_SOURCES
                        ${PERASTAGE_PUBLICATION_TEST_TARGET} SOURCES)
    if(PERASTAGE_PUBLICATION_TEST_SOURCES AND
       "../core/fixture_gdtf_derivative_publication.cpp" IN_LIST PERASTAGE_PUBLICATION_TEST_SOURCES)
        target_link_libraries(${PERASTAGE_PUBLICATION_TEST_TARGET} PRIVATE
                              perastage_gdtf_publication_resources
                              perastage_gdtf_filename_policy)
    endif()
endforeach()

add_executable(user_manual_resolver_test user_manual_resolver_test.cpp
    ../core/user_manual/manual_resolver.cpp ../core/localization/app_language.cpp
    ../core/filesystem_path_utils.cpp ../core/utf8_utils.cpp)
target_include_directories(user_manual_resolver_test PRIVATE ../core)
target_compile_definitions(user_manual_resolver_test PRIVATE
    PERASTAGE_ENABLE_LOCALIZATION=$<BOOL:${PERASTAGE_ENABLE_LOCALIZATION}>)
add_test(NAME UserManualResolver COMMAND user_manual_resolver_test)
set_tests_properties(UserManualResolver PROPERTIES LABELS "standard-strict;unit;help")

add_executable(markdown_renderer_test markdown_renderer_test.cpp ../core/markdown.cpp)
target_include_directories(markdown_renderer_test PRIVATE ../core)
add_test(NAME MarkdownRenderer COMMAND markdown_renderer_test ${CMAKE_SOURCE_DIR}/docs/user)
set_tests_properties(MarkdownRenderer PROPERTIES LABELS "standard-strict;unit;help")

add_executable(user_manual_dialog_test user_manual_dialog_test.cpp
    ../gui/user_manual_dialog.cpp ../gui/mainwindow_menu_text_utils.cpp
    ../core/projectutils.cpp ../core/apppaths.cpp ../core/library/library_bootstrap.cpp
    ../core/user_manual/manual_resolver.cpp ../core/localization/app_language.cpp
    ../core/filesystem_path_utils.cpp ../core/utf8_utils.cpp ../core/markdown.cpp)
target_include_directories(user_manual_dialog_test PRIVATE ../core ../gui)
target_compile_definitions(user_manual_dialog_test PRIVATE
    PERASTAGE_ENABLE_LOCALIZATION=$<BOOL:${PERASTAGE_ENABLE_LOCALIZATION}>)
target_link_libraries(user_manual_dialog_test PRIVATE
    perastage_runtime_storage ${wxWidgets_LIBRARIES})
add_test(NAME UserManualDialog COMMAND user_manual_dialog_test ${CMAKE_SOURCE_DIR}/docs/user)
set_tests_properties(UserManualDialog PROPERTIES LABELS "standard-strict;integration;gui;help")
if(Python3_Interpreter_FOUND AND PERASTAGE_ENABLE_LOCALIZATION)
  add_test(NAME UserManualRuntimeStaging COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/check_user_manual_staging.py --cmake ${CMAKE_COMMAND}
      --runtime-probe $<TARGET_FILE:user_manual_dialog_test>)
  set_tests_properties(UserManualRuntimeStaging PROPERTIES
      LABELS "standard-strict;integration;gui;help;cmake" TIMEOUT 120)
endif()

add_executable(console_help_test console_help_test.cpp
    ../core/user_manual/console_help.cpp ../core/user_manual/manual_resolver.cpp
    ../core/localization/app_language.cpp ../core/filesystem_path_utils.cpp
    ../core/utf8_utils.cpp ../core/markdown.cpp)
target_include_directories(console_help_test PRIVATE ../core)
target_compile_definitions(console_help_test PRIVATE
    PERASTAGE_ENABLE_LOCALIZATION=$<BOOL:${PERASTAGE_ENABLE_LOCALIZATION}>)
add_test(NAME ConsoleHelp COMMAND console_help_test ${CMAKE_SOURCE_DIR}/docs/user)
set_tests_properties(ConsoleHelp PROPERTIES LABELS "standard-strict;unit;help")

add_executable(cache_service_test cache_service_test.cpp
               ../core/cache_paths.cpp ../core/cache_service.cpp ../core/cache_limits.cpp
               ../core/filesystem_path_utils.cpp
               ../viewer3d/resources/mesh_processing.cpp)
target_include_directories(cache_service_test PRIVATE ../core ../viewer3d ../models)
target_link_libraries(cache_service_test PRIVATE meshoptimizer::meshoptimizer)
add_test(NAME CacheService COMMAND cache_service_test)
set_tests_properties(CacheService PROPERTIES LABELS "standard-strict;core;viewer3d")
add_bash_policy_test(PersistentCacheBoundary
                    ${CMAKE_CURRENT_SOURCE_DIR}/check_persistent_cache_boundary.sh
                    LABELS standard-strict architecture core gui viewer3d)

add_executable(gdtf_electrical_power_test gdtf_electrical_power_test.cpp
               ../core/gdtf_mutation_audit.cpp build_info_stub.cpp)
target_include_directories(gdtf_electrical_power_test PRIVATE ../core ../models ../third_party)
target_link_libraries(gdtf_electrical_power_test PRIVATE perastage_gdtf_read tinyxml2::tinyxml2)
add_test(NAME GdtfElectricalPower COMMAND gdtf_electrical_power_test)
set_perastage_test_labels(GdtfElectricalPower LAYER standard-strict DOMAINS gdtf core)

add_executable(gdtf_description_header_compile_test
               gdtf_description_header_compile_test.cpp)
set_property(TARGET gdtf_description_header_compile_test
             PROPERTY INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/core")
add_test(NAME GdtfDescriptionHeaderCompile COMMAND gdtf_description_header_compile_test)
set_perastage_test_labels(GdtfDescriptionHeaderCompile
                         LAYER standard-strict DOMAINS gdtf core architecture)

add_executable(gdtf_model_svg_inspection_test
               gdtf_model_svg_inspection_test.cpp
               support/gdtf_test_fixture_builder.cpp
               ../core/symbols/standard_gdtf_svg.cpp
               ../core/symbols/standard_gdtf_completion.cpp
               ../core/symbols/Symbol2DSvg.cpp
               ../core/fixture_gdtf_derivative_contract.cpp
               ../core/fixture_gdtf_derivative_publication.cpp
               ../core/gdtf_canonicalizer.cpp)
target_include_directories(gdtf_model_svg_inspection_test PRIVATE ../core support)
target_link_libraries(gdtf_model_svg_inspection_test PRIVATE
                      perastage_gdtf_filename_policy
                      perastage_test_required_fixture_svg
                      perastage_gdtf_publication_resources
                      perastage_inspection_validation perastage_uuid
                      ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME GdtfModelSvgInspection COMMAND gdtf_model_svg_inspection_test)
set_perastage_test_labels(GdtfModelSvgInspection
                         LAYER standard-strict DOMAINS core gdtf symbols zip)
add_executable(gdtf_geometry_inspection_test gdtf_geometry_inspection_test.cpp)
target_include_directories(gdtf_geometry_inspection_test PRIVATE ../viewer3d ../models)
add_test(NAME GdtfGeometryInspection COMMAND gdtf_geometry_inspection_test)
set_perastage_test_labels(GdtfGeometryInspection
                         LAYER standard-strict DOMAINS viewer3d gdtf)

add_bash_policy_test(GdtfModelSvgBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_model_svg_boundary.sh
    LABELS standard-strict architecture gdtf symbols)

add_executable(viewer3d_progressive_resource_test
    viewer3d_progressive_resource_test.cpp viewer3d_progressive_resource_stubs.cpp
    ../viewer3d/resources/resource_sync_system.cpp
    ../viewer3d/resources/resource_path_search.cpp
    ../viewer3d/resources/mesh_processing.cpp
    ../core/cache_paths.cpp ../core/cache_service.cpp ../core/cache_limits.cpp)
target_include_directories(viewer3d_progressive_resource_test BEFORE PRIVATE
                           ../viewer3d ../core ../models ../third_party)
target_link_libraries(viewer3d_progressive_resource_test PRIVATE
                      perastage_runtime_storage meshoptimizer::meshoptimizer ${_wx_base_libs})
add_test(NAME Viewer3DProgressiveResources COMMAND viewer3d_progressive_resource_test)
set_tests_properties(Viewer3DProgressiveResources PROPERTIES LABELS "unit;viewer3d;performance")

add_executable(progressive_load_policy_test progressive_load_policy_test.cpp)
target_include_directories(progressive_load_policy_test PRIVATE ../viewer3d)
add_test(NAME ProgressiveLoadPolicy COMMAND progressive_load_policy_test)
set_tests_properties(ProgressiveLoadPolicy PROPERTIES LABELS "unit;viewer3d;performance")

add_executable(viewer_load_status_test viewer_load_status_test.cpp ../gui/viewer_load_status.cpp)
target_include_directories(viewer_load_status_test PRIVATE ../gui)
target_link_libraries(viewer_load_status_test PRIVATE ${wxWidgets_LIBRARIES})
if(PERASTAGE_XVFB_RUN)
  add_test(NAME ViewerLoadStatus COMMAND "${PERASTAGE_XVFB_RUN}" -a "$<TARGET_FILE:viewer_load_status_test>")
else()
  add_test(NAME ViewerLoadStatus COMMAND viewer_load_status_test)
endif()
set_tests_properties(ViewerLoadStatus PROPERTIES LABELS "gui;viewer3d;performance")

add_executable(packaged_viewer_cache_test packaged_viewer_cache_test.cpp
    ../core/cache_paths.cpp ../core/cache_service.cpp ../core/cache_limits.cpp
    ../viewer3d/resources/mesh_processing.cpp)
target_include_directories(packaged_viewer_cache_test BEFORE PRIVATE
                           ../core ../viewer3d ../models ../mvr)
target_link_libraries(packaged_viewer_cache_test PRIVATE perastage_mvr_read
                      meshoptimizer::meshoptimizer ${_wx_base_libs})
add_test(NAME PackagedViewerCache COMMAND packaged_viewer_cache_test)
set_tests_properties(PackagedViewerCache PROPERTIES LABELS "unit;viewer3d;mvr;performance")
if(BASH_EXECUTABLE)
  add_bash_policy_test(Viewer3DPerformanceBoundary
      ${CMAKE_CURRENT_SOURCE_DIR}/check_viewer3d_performance_boundary.sh
      LABELS architecture viewer3d performance)
endif()

# Shared Layer identity ownership for direct-source scene consumers.
get_property(LAYER_DOMAIN_TESTS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(layer_test IN LISTS LAYER_DOMAIN_TESTS)
  get_target_property(layer_type ${layer_test} TYPE)
  if(layer_type STREQUAL "EXECUTABLE" OR layer_type STREQUAL "OBJECT_LIBRARY")
    target_link_libraries(${layer_test} PRIVATE perastage_layer_identity)
  endif()
endforeach()

# Reuse the established application import/export test adapters for Layer regressions.
target_sources(mvr_exporter_compliance_test PRIVATE
    mvr_layer_uuid_identity_test_support.cpp
    mvr_exporter_geometry_test_support.cpp)
target_link_libraries(mvr_exporter_compliance_test PRIVATE perastage_inspection_validation)
add_test(NAME MvrLayerUuidIdentity COMMAND mvr_exporter_compliance_test layer-uuid)
set_tests_properties(MvrLayerUuidIdentity PROPERTIES LABELS "standard-strict;mvr;layers;project"
    ENVIRONMENT "PERASTAGE_LIBRARY_PATH=${PERASTAGE_TEST_LIBRARY_PATH}")
if(BASH_EXECUTABLE)
  add_bash_policy_test(LayerUuidIdentityBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_layer_uuid_identity_boundary.sh)
endif()

add_executable(decimal_parse_test decimal_parse_test.cpp)
target_include_directories(decimal_parse_test PRIVATE ../core)
target_compile_features(decimal_parse_test PRIVATE cxx_std_20)
add_test(NAME DecimalParsingCompatibility COMMAND decimal_parse_test)

add_executable(gdtf_download_queue_dialog_test
               gdtf_download_queue_dialog_test.cpp
               ../gui/gdtf_download_queue_dialog.cpp
               ../gui/gdtf_download_queue_table.cpp)
target_include_directories(gdtf_download_queue_dialog_test PRIVATE ../gui ../core ../models)
target_link_libraries(gdtf_download_queue_dialog_test PRIVATE ${wxWidgets_LIBRARIES})
if(PERASTAGE_XVFB_RUN)
  add_test(NAME GdtfDownloadQueueDialog
           COMMAND "${PERASTAGE_XVFB_RUN}" -a "$<TARGET_FILE:gdtf_download_queue_dialog_test>")
else()
  add_test(NAME GdtfDownloadQueueDialog COMMAND gdtf_download_queue_dialog_test)
endif()
set_tests_properties(GdtfDownloadQueueDialog PROPERTIES LABELS "gui;mvr;gdtf" TIMEOUT 30)

add_bash_policy_test(MvrDownloadQueueBoundary
                     "${CMAKE_CURRENT_SOURCE_DIR}/check_mvr_download_queue_boundary.sh"
                     LABELS architecture mvr gui)
add_executable(gdtf_resolution_test gdtf_resolution_test.cpp)
target_include_directories(gdtf_resolution_test PRIVATE ../core)
target_link_libraries(gdtf_resolution_test PRIVATE perastage_gdtf_resolution)
add_test(NAME GdtfResolution COMMAND gdtf_resolution_test)
set_perastage_test_labels(GdtfResolution LAYER standard-strict DOMAINS core gdtf mvr)

add_executable(gdtf_resolution_resources_test gdtf_resolution_resources_test.cpp)
target_include_directories(gdtf_resolution_resources_test PRIVATE ../core ../mvr)
target_link_libraries(gdtf_resolution_resources_test PRIVATE
    perastage_gdtf_resolution perastage_gdtf_resolution_resources
    perastage_runtime_storage ${wxWidgets_LIBRARIES})
add_test(NAME GdtfResolutionResources COMMAND gdtf_resolution_resources_test)
set_perastage_test_labels(GdtfResolutionResources LAYER standard-strict DOMAINS core gdtf mvr)

add_bash_policy_test(GdtfResolutionBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_gdtf_resolution_boundary.sh
    LABELS standard-strict architecture core gui gdtf mvr)

add_executable(mvr_gdtf_resolution_dialog_test
    mvr_gdtf_resolution_dialog_test.cpp
    ../gui/gdtf_download_queue_dialog.cpp
    ../gui/gdtf_download_queue_table.cpp
    ../gui/mvr_gdtf_resolution_dialog.cpp
    ../gui/mvr_gdtf_resolution_actions.cpp
    ../gui/mvr_gdtf_resolution_sources.cpp
    ../gui/mvr_gdtf_resolution_worker.cpp
    ../gui/gdtfsearchdialog.cpp
    ../gui/gdtf_catalog_details_panel.cpp
    ../core/gdtf_catalog_browser_model.cpp
    ../mvr/gdtf_catalog_parser.cpp)
target_include_directories(mvr_gdtf_resolution_dialog_test PRIVATE ../gui ../core ../mvr ../third_party)
target_link_libraries(mvr_gdtf_resolution_dialog_test PRIVATE
    perastage_gdtf_resolution perastage_gdtf_resolution_resources
    perastage_runtime_storage ${wxWidgets_LIBRARIES})
add_test(NAME MvrGdtfResolutionDialog COMMAND mvr_gdtf_resolution_dialog_test)
set_tests_properties(MvrGdtfResolutionDialog PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 45)
set_perastage_test_labels(MvrGdtfResolutionDialog LAYER standard-strict DOMAINS gui gdtf mvr)

add_executable(project_save_ui_test project_save_ui_test.cpp ../gui/project_save_ui.cpp)
target_include_directories(project_save_ui_test PRIVATE ../gui ../core)
target_link_libraries(project_save_ui_test PRIVATE ${wxWidgets_LIBRARIES})
if(UNIX AND NOT APPLE AND PERASTAGE_XVFB_RUN)
    add_test(NAME ProjectSaveUi COMMAND "${PERASTAGE_XVFB_RUN}" -a "$<TARGET_FILE:project_save_ui_test>")
else()
    add_test(NAME ProjectSaveUi COMMAND project_save_ui_test)
endif()
set_library_env(ProjectSaveUi)
if(UNIX AND NOT APPLE AND PERASTAGE_XVFB_RUN)
    add_test(NAME LayoutLegendPreview COMMAND "${PERASTAGE_XVFB_RUN}" -a "$<TARGET_FILE:layout_legend_preview_test>")
else()
    add_test(NAME LayoutLegendPreview COMMAND layout_legend_preview_test)
endif()
set_library_env(LayoutLegendPreview)
option(PERASTAGE_REQUIRE_POPPLER_TESTS "Require independent PDF validation tools" OFF)
find_program(PERASTAGE_PDFTOPPM NAMES pdftoppm)
find_program(PERASTAGE_PDFTOTEXT NAMES pdftotext)
find_program(PERASTAGE_PDFFONTS NAMES pdffonts)
find_program(PERASTAGE_PDFINFO NAMES pdfinfo)
if(PERASTAGE_PDFTOTEXT AND PERASTAGE_PDFFONTS AND PERASTAGE_PDFINFO)
    add_test(NAME LayoutLicensedFontsPdf COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_licensed_fonts_pdf.py"
        "$<TARGET_FILE:layout_legend_pdf_test>"
        "${PERASTAGE_PDFFONTS}" "${PERASTAGE_PDFTOTEXT}" "${PERASTAGE_PDFINFO}")
    add_test(NAME LayoutInstalledFontsPdf COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_system_fonts_pdf.py"
        "$<TARGET_FILE:layout_legend_pdf_test>"
        "${PERASTAGE_PDFFONTS}" "${PERASTAGE_PDFTOTEXT}" "${PERASTAGE_PDFINFO}")
    set_library_env(LayoutInstalledFontsPdf)
    set_tests_properties(LayoutInstalledFontsPdf PROPERTIES LABELS "layout;pdf;typography")
    set_library_env(LayoutLicensedFontsPdf)
    set_tests_properties(LayoutLicensedFontsPdf PROPERTIES LABELS "layout;pdf;typography")
elseif(PERASTAGE_REQUIRE_POPPLER_TESTS)
    message(FATAL_ERROR "LayoutLicensedFontsPdf requires pdftotext, pdffonts and pdfinfo from Poppler.")
else()
    message(STATUS "LayoutLicensedFontsPdf is unavailable. Install pdftotext, pdffonts and pdfinfo or run LayoutLegendPdf for structural checks.")
endif()

if(UNIX AND NOT APPLE AND PERASTAGE_XVFB_RUN AND PERASTAGE_PDFTOPPM)
    add_test(NAME LayoutLegendRasterParity COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_legend_raster_parity.py"
        --preview "$<TARGET_FILE:layout_legend_preview_test>"
        --pdf "$<TARGET_FILE:layout_legend_pdf_test>"
        --xvfb "${PERASTAGE_XVFB_RUN}" --pdftoppm "${PERASTAGE_PDFTOPPM}")
    set_library_env(LayoutLegendRasterParity)
    set_tests_properties(LayoutLegendRasterParity PROPERTIES LABELS "layout;pdf;gui" TIMEOUT 120)
endif()
set_perastage_test_labels(ProjectSaveUi LAYER unit DOMAINS project gui)
add_bash_policy_test(ProjectSaveUiBoundary ${CMAKE_CURRENT_SOURCE_DIR}/check_project_save_ui_boundary.sh LABELS "project;gui;architecture")
add_bash_policy_test(ProjectRecoveryBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_project_recovery_boundary.sh LABELS "project;mvr;architecture")

# GTK exposes the native custom controls as wxWindows for this interaction test.
if(UNIX AND NOT APPLE)
    add_executable(mvr_export_dialog_test mvr_export_dialog_test.cpp ../gui/mvr_export_dialog.cpp)
    target_include_directories(mvr_export_dialog_test PRIVATE ../gui ../mvr)
    target_link_libraries(mvr_export_dialog_test PRIVATE ${wxWidgets_LIBRARIES})
    if(PERASTAGE_XVFB_RUN)
        add_test(NAME MvrExportDialog COMMAND "${PERASTAGE_XVFB_RUN}" -a "$<TARGET_FILE:mvr_export_dialog_test>")
    else()
        add_test(NAME MvrExportDialog COMMAND mvr_export_dialog_test)
    endif()
    set_tests_properties(MvrExportDialog PROPERTIES TIMEOUT 60)
    set_library_env(MvrExportDialog)
    set_perastage_test_labels(MvrExportDialog LAYER unit DOMAINS mvr gui)
endif()

add_executable(mvr_matrix_precision_test mvr_matrix_precision_test.cpp)
target_link_libraries(mvr_matrix_precision_test PRIVATE perastage_mvr_read tinyxml2::tinyxml2)
add_test(NAME MvrMatrixPrecision COMMAND mvr_matrix_precision_test)
set_library_env(MvrMatrixPrecision)
set_perastage_test_labels(MvrMatrixPrecision LAYER standard-strict DOMAINS mvr)

target_compile_definitions(pdf_writer_test PRIVATE PERASTAGE_TEST_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resources")
target_compile_definitions(fixture_label_overrides_reconcile_test PRIVATE PERASTAGE_TEST_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resources")

add_executable(fixture_patch_service_test fixture_patch_service_test.cpp)
target_include_directories(fixture_patch_service_test PRIVATE ../core ../models)
add_test(NAME FixturePatchService COMMAND fixture_patch_service_test)
set_perastage_test_labels(FixturePatchService LAYER standard-strict DOMAINS mvr core)
add_bash_policy_test(FixturePatchPreservationBoundary
                    ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_patch_preservation_boundary.sh
                    LABELS standard-strict mvr core architecture)

add_test(NAME MvrImportAnomalyRoundtrip COMMAND project_preserved_fields_roundtrip_test --anomalies)
set_library_env(MvrImportAnomalyRoundtrip)
target_sources(project_preserved_fields_roundtrip_test PRIVATE support/mvr_anomaly_characterization.h)
set_perastage_test_labels(MvrImportAnomalyRoundtrip LAYER standard-strict DOMAINS mvr project)

foreach(binding_case IN ITEMS absent whitespace valid missing-mode empty-mode network v16)
  add_test(NAME MvrImportAnomaly-${binding_case} COMMAND project_preserved_fields_roundtrip_test --anomalies-${binding_case})
  set_library_env(MvrImportAnomaly-${binding_case})
  set_perastage_test_labels(MvrImportAnomaly-${binding_case} LAYER standard-strict DOMAINS mvr project)
endforeach()

target_sources(project_preserved_fields_roundtrip_test PRIVATE support/mvr_publication_cases.h)
foreach(publication_case IN ITEMS range field class focus connection model texture gdtf mode matrix addresses range-unit range-custom source-media definition symbol-cycle duplicate-symbol source-binding source-gobo truss-edits truss-zero power-edits power-physical class-invalid class-duplicate object-symbol color gdtf-content gdtf-sections position affine-source ambiguous-connection wrong-connection acquisition)
  add_test(NAME MvrPublication-${publication_case} COMMAND project_preserved_fields_roundtrip_test --publication-${publication_case})
  set_library_env(MvrPublication-${publication_case})
  set_perastage_test_labels(MvrPublication-${publication_case} LAYER standard-strict DOMAINS mvr project)
endforeach()

# The archive writer shares the same atomic publication contract as PSTG.
target_link_libraries(mvr_export_archive_writer_test PRIVATE perastage_project_archive_publication)

add_executable(event_table_composition_test event_table_composition_test.cpp)
target_link_libraries(event_table_composition_test PRIVATE perastage_legend_composition)
target_compile_definitions(event_table_composition_test PRIVATE
    PERASTAGE_TEST_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resources")
add_test(NAME EventTableComposition COMMAND event_table_composition_test)

add_executable(layout_event_table_preview_test layout_event_table_preview_test.cpp
    layout_legend_pdf_resources_stub.cpp ../gui/layout_event_table_renderer.cpp
    ../gui/document_text_renderer.cpp ../viewer2d/pdf/layout_pdf_event_table_renderer.cpp
    ../viewer2d/pdf/pdf_unicode_fonts.cpp
    ../viewer2d/pdf/pdf_objects.cpp)
target_include_directories(layout_event_table_preview_test PRIVATE ../gui ../viewer2d ../viewer2d/pdf
    ../core/layouts ../core/print ../models ../viewer_common ../viewer3d ../third_party)
target_compile_definitions(layout_event_table_preview_test PRIVATE
    PERASTAGE_TEST_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resources")
target_link_libraries(layout_event_table_preview_test PRIVATE perastage_legend_composition ${wxWidgets_LIBRARIES})
if(TARGET ZLIB::ZLIB)
    target_link_libraries(layout_event_table_preview_test PRIVATE ZLIB::ZLIB)
endif()
if(UNIX AND NOT APPLE AND PERASTAGE_XVFB_RUN)
    add_test(NAME LayoutEventTablePreview COMMAND "${PERASTAGE_XVFB_RUN}" -a "$<TARGET_FILE:layout_event_table_preview_test>")
else()
    add_test(NAME LayoutEventTablePreview COMMAND layout_event_table_preview_test)
endif()
set_library_env(LayoutEventTablePreview)

set(EVENT_TABLE_PDF_TEXT_ARGS)
if(PERASTAGE_PDFTOTEXT)
    list(APPEND EVENT_TABLE_PDF_TEXT_ARGS --pdftotext "${PERASTAGE_PDFTOTEXT}")
endif()
if(UNIX AND NOT APPLE AND PERASTAGE_XVFB_RUN AND PERASTAGE_PDFTOPPM)
    add_test(NAME LayoutEventTableRasterParity COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_legend_raster_parity.py"
        --preview "$<TARGET_FILE:layout_event_table_preview_test>"
        --pdf "$<TARGET_FILE:layout_legend_pdf_test>" --pdf-argument event-table ${EVENT_TABLE_PDF_TEXT_ARGS}
        --xvfb "${PERASTAGE_XVFB_RUN}" --pdftoppm "${PERASTAGE_PDFTOPPM}")
    set_library_env(LayoutEventTableRasterParity)
    set_tests_properties(LayoutEventTableRasterParity PROPERTIES LABELS "layout;pdf;gui" TIMEOUT 120)
endif()
add_bash_policy_test(EventTableCompositionBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_event_table_composition_boundary.sh
    LABELS "architecture;layout;pdf")

add_executable(layout_page_mapping_pdf_test
    layout_vector_capture_test.cpp ../viewer2d/symbolcache.cpp
    layout_page_mapping_pdf_test.cpp layout_physical_viewport_pdf_test.cpp layout_legend_pdf_resources_stub.cpp
    ../core/print/PageSetup.cpp
    ../viewer2d/pdf/layout_pdf_text_renderer.cpp
    ../core/units/units.cpp
    ../viewer2d/pdf/layout_pdf_exporter.cpp
    ../viewer2d/pdf/layout_pdf_event_table_renderer.cpp
    ../viewer2d/pdf/layout_pdf_legend_renderer.cpp
    ../viewer2d/legend_composition_adapter.cpp
    ../viewer2d/pdf/layout_pdf_symbol_usage.cpp
    ../viewer2d/pdf/pdf_draw_commands.cpp
    ../viewer2d/pdf/pdf_objects.cpp
    ../viewer2d/pdf/pdf_unicode_fonts.cpp
    ../viewer2d/pdf/pdf_writer.cpp
    ../viewer2d/viewer2dcommandrenderer.cpp)
target_include_directories(layout_page_mapping_pdf_test PRIVATE
    ../viewer2d ../viewer2d/pdf ../core ../core/layouts ../core/print
    ../models ../gui ../viewer_common ../viewer3d ../third_party)
target_compile_definitions(layout_page_mapping_pdf_test PRIVATE
    PERASTAGE_TEST_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resources")
target_link_libraries(layout_page_mapping_pdf_test PRIVATE perastage_project_archive_publication
    perastage_typography perastage_legend_composition ${wxWidgets_LIBRARIES})
if(TARGET ZLIB::ZLIB)
    target_link_libraries(layout_page_mapping_pdf_test PRIVATE ZLIB::ZLIB)
endif()
add_test(NAME LayoutPageMappingPdf COMMAND layout_page_mapping_pdf_test)

add_executable(page_output_mapping_test page_output_mapping_test.cpp ../core/print/PageSetup.cpp)
target_include_directories(page_output_mapping_test PRIVATE ../core ../core/print)
add_test(NAME PageOutputMapping COMMAND page_output_mapping_test)
add_executable(layout_export_input_test layout_export_input_test.cpp document_font_picker_test.cpp
    layout_text_rendering_test.cpp layout_properties_test.cpp layout_scale_preview_test.cpp
    ../gui/layout_scale_preview.cpp
    ../gui/layout_text_properties.cpp ../gui/layout_properties_provider.cpp ../gui/properties_panel.cpp
    ../core/print/PageSetup.cpp ../core/units/units.cpp
    ../gui/document_font_choice.cpp ../gui/document_font_popup.cpp ../gui/layouttextdialog.cpp
    layout_physical_viewport_preview_test.cpp ../viewer2d/viewer2d_coordinate_math.cpp
    ../gui/layout_viewport_properties.cpp
    ../gui/layout_viewport_preview.cpp ../gui/document_text_renderer.cpp
    ../viewer2d/viewer2dcommandrenderer.cpp
    layout_legend_pdf_resources_stub.cpp ../gui/layout_image_export.cpp ../gui/layouttextutils.cpp
    ../gui/layouttext_legacy_xml.cpp ../viewer2d/pdf/layout_pdf_text_renderer.cpp
    ../viewer2d/pdf/pdf_unicode_fonts.cpp ../viewer2d/pdf/pdf_objects.cpp)
target_include_directories(layout_export_input_test PRIVATE ../gui ../viewer2d ../core ../core/layouts
    ../core/print ../models ../viewer_common ../viewer3d ../third_party)
target_compile_definitions(layout_export_input_test PRIVATE PERASTAGE_TEST_RESOURCE_DIR="${CMAKE_SOURCE_DIR}/resources")
target_link_libraries(layout_export_input_test PRIVATE ${_wx_libs} perastage_typography)
if(TARGET ZLIB::ZLIB)
    target_link_libraries(layout_export_input_test PRIVATE ZLIB::ZLIB)
endif()
if(UNIX AND NOT APPLE AND PERASTAGE_XVFB_RUN)
    add_test(NAME LayoutExportInput COMMAND "${PERASTAGE_XVFB_RUN}" -a "$<TARGET_FILE:layout_export_input_test>")
else()
    add_test(NAME LayoutExportInput COMMAND layout_export_input_test)
endif()
set_library_env(LayoutExportInput)
add_bash_policy_test(LayoutPageMappingBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_page_mapping_boundary.sh LABELS "architecture;layout;pdf")
if(UNIX AND NOT APPLE AND PERASTAGE_PDFTOPPM)
    add_test(NAME LayoutPageMappingRaster COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/check_layout_page_mapping_raster.py"
        --exporter "$<TARGET_FILE:layout_page_mapping_pdf_test>" --pdftoppm "${PERASTAGE_PDFTOPPM}")
    set_library_env(LayoutPageMappingRaster)
    set_tests_properties(LayoutPageMappingRaster PROPERTIES LABELS "layout;pdf" TIMEOUT 120)
endif()

add_executable(manual_patch_test manual_patch_test.cpp ../core/patchmanager.cpp)
target_include_directories(manual_patch_test PRIVATE ../gui)
target_link_libraries(manual_patch_test PRIVATE perastage_query_core perastage_mvr_scene_model)
add_test(NAME ManualPatch COMMAND manual_patch_test)
set_tests_properties(ManualPatch PROPERTIES LABELS "unit;core;gui;query")

add_executable(dmx_patch_snapshot_test dmx_patch_snapshot_test.cpp)
target_link_libraries(dmx_patch_snapshot_test PRIVATE perastage_dmx_patch)
add_test(NAME DmxPatchSnapshot COMMAND dmx_patch_snapshot_test)
set_library_env(DmxPatchSnapshot)
set_perastage_test_labels(DmxPatchSnapshot LAYER unit DOMAINS core gdtf mvr)

add_executable(dmx_patch_canvas_test dmx_patch_canvas_test.cpp
               ../gui/patch/break_editor.cpp
               ../gui/patch/dmx_patch_canvas.cpp ../gui/patch/dmx_patch_highlight.cpp
               ../gui/patch/viewport_patch_workspace.cpp)
target_include_directories(dmx_patch_canvas_test PRIVATE ../gui)
target_link_libraries(dmx_patch_canvas_test PRIVATE perastage_dmx_patch ${wxWidgets_LIBRARIES})
if(UNIX AND NOT APPLE AND POSITION_TOOL_XVFB_RUN)
  add_test(NAME DmxPatchCanvas COMMAND "${POSITION_TOOL_XVFB_RUN}" -a "$<TARGET_FILE:dmx_patch_canvas_test>")
else()
  add_test(NAME DmxPatchCanvas COMMAND dmx_patch_canvas_test)
endif()
set_library_env(DmxPatchCanvas)
set_perastage_test_labels(DmxPatchCanvas LAYER integration DOMAINS gui)
set_tests_properties(DmxPatchCanvas PROPERTIES TIMEOUT 60)

add_executable(fixture_symbol_preparation_notifications_test
    fixture_symbol_preparation_notifications_test.cpp
    ../gui/services/fixture_symbol_preparation_notifications.cpp
    ../core/symbols/fixture_symbol_preparation_coordinator.cpp)
target_include_directories(fixture_symbol_preparation_notifications_test PRIVATE ../core ../gui)
target_link_libraries(fixture_symbol_preparation_notifications_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME FixtureSymbolPreparationNotifications COMMAND fixture_symbol_preparation_notifications_test)

add_executable(fixture_gdtf_resolution_logging_test
    fixture_gdtf_resolution_logging_test.cpp
    ../gui/fixtures/fixture_gdtf_resolution.cpp
    ../models/fixture.cpp ../models/mvrscene.cpp ../models/truss.cpp
    ../models/sceneobject.cpp ../models/layer.cpp)
target_include_directories(fixture_gdtf_resolution_logging_test PRIVATE ../core ../gui ../models ../third_party)
target_link_libraries(fixture_gdtf_resolution_logging_test PRIVATE ${wxWidgets_LIBRARIES})
add_test(NAME FixtureGdtfResolutionLogging COMMAND fixture_gdtf_resolution_logging_test)

add_executable(fixture_symbol_preparation_scheduling_test
    fixture_symbol_preparation_scheduling_test.cpp
    ../gui/services/fixture_symbol_preparation_service.cpp
    ../gui/services/fixture_symbol_preparation_notifications.cpp
    ../gui/services/fixture_symbol_processing_worker.cpp
    ../gui/fixtures/fixture_gdtf_resolution.cpp
    ../core/symbols/fixture_symbol_preparation_coordinator.cpp
    ../core/symbols/fixture_symbol_preparation_requests.cpp
    ../core/symbols/fixture_symbol_resource_revision.cpp
    ../core/filesystem_path_utils.cpp
    ../models/fixture.cpp ../models/mvrscene.cpp ../models/truss.cpp
    ../models/sceneobject.cpp ../models/layer.cpp)
target_include_directories(fixture_symbol_preparation_scheduling_test BEFORE PRIVATE
    support/fixture_symbol_preparation ../gui ../core ../models ../third_party
    ../viewer3d/resources)
target_link_libraries(fixture_symbol_preparation_scheduling_test PRIVATE ${wxWidgets_LIBRARIES})
foreach(scenario complete epoch manual source destroy retry modes reopen touch unavailable)
    add_test(NAME FixtureSymbolPreparationScheduling.${scenario}
        COMMAND fixture_symbol_preparation_scheduling_test ${scenario})
endforeach()

# Offline replacement lifecycle through the real project and canonical MVR APIs.
target_link_libraries(mvr_exporter_compliance_test PRIVATE perastage_gdtf_resolution_resources)
add_test(NAME MvrGdtfReplacementPersistence COMMAND mvr_exporter_compliance_test replacement)
set_library_env(MvrGdtfReplacementPersistence)
set_perastage_test_labels(MvrGdtfReplacementPersistence LAYER standard-strict DOMAINS mvr gdtf project zip)

# Load retained replacement geometry with the production GDTF loader.
target_sources(gdtfloader_file_model_cache_identity_test PRIVATE support/gdtf_test_fixture_builder.cpp)
target_include_directories(gdtfloader_file_model_cache_identity_test PRIVATE ../core)
target_link_libraries(gdtfloader_file_model_cache_identity_test PRIVATE perastage_gdtf_resolution_resources)

set_tests_properties(MvrGdtfReplacementPersistence PROPERTIES FIXTURES_SETUP GdtfReplacementProject)
add_test(NAME MvrGdtfReplacementProcessReload COMMAND mvr_exporter_compliance_test replacement-restart)
set_tests_properties(MvrGdtfReplacementProcessReload PROPERTIES FIXTURES_REQUIRED GdtfReplacementProject)
set_library_env(MvrGdtfReplacementProcessReload)
set_perastage_test_labels(MvrGdtfReplacementProcessReload LAYER standard-strict DOMAINS mvr gdtf project zip)

# Directly cover the canonical publication repair boundary.
target_sources(mvr_export_preparation_test PRIVATE support/gdtf_test_fixture_builder.cpp)

add_bash_policy_test(LayoutPhysicalViewportBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_physical_viewport_boundary.sh LABELS "architecture;layout;pdf")

# Exercise both print UI profiles within the Debug CI matrix.
foreach(profile IN ITEMS Debug Release)
    add_executable(layout_physical_print_defaults_${profile}_test
        layout_physical_print_defaults_test.cpp ../gui/ui_feature_flags.cpp ../core/print/PageSetup.cpp)
    target_include_directories(layout_physical_print_defaults_${profile}_test PRIVATE
        ../gui ../core/print ../core/layouts)
    if(profile STREQUAL "Release")
        target_compile_definitions(layout_physical_print_defaults_${profile}_test PRIVATE PERASTAGE_EXPECT_RELEASE=1)
    else()
        target_compile_definitions(layout_physical_print_defaults_${profile}_test PRIVATE PERASTAGE_EXPECT_RELEASE=0)
    endif()
    add_test(NAME LayoutPhysicalPrintDefaults${profile} COMMAND layout_physical_print_defaults_${profile}_test)
endforeach()
add_executable(scene_alignment_test scene_alignment_test.cpp)
target_link_libraries(scene_alignment_test PRIVATE perastage_scene_alignment perastage_mvr_scene_model)
add_test(NAME SceneAlignment COMMAND scene_alignment_test)
set_perastage_test_labels(SceneAlignment LAYER standard-strict DOMAINS unit command geometry)

add_executable(scene_alignment_bounds_test scene_alignment_bounds_test.cpp
    support/gdtf_test_fixture_builder.cpp build_info_stub.cpp consolepanel_stub.cpp
    ../core/scene_alignment_bounds.cpp ../core/geometry_bounds_resolver.cpp
    ../core/runtime_storage.cpp ../core/logger.cpp ${PERASTAGE_TEST_GDTFLOADER_OBJECTS})
target_include_directories(scene_alignment_bounds_test BEFORE PRIVATE ../viewer3d)
target_include_directories(scene_alignment_bounds_test PRIVATE
    . ../core ../viewer3d ../models ../gui ../third_party)
target_link_libraries(scene_alignment_bounds_test PRIVATE perastage_scene_alignment
    perastage_mvr_scene_model perastage_test_gdtf_archive_reader
    perastage_gdtf_publication_resources perastage_test_path_utils perastage_test_diagnostics
    perastage_test_active_dictionary_storage ${wxWidgets_LIBRARIES} tinyxml2::tinyxml2)
add_test(NAME SceneAlignmentPhysicalBounds COMMAND scene_alignment_bounds_test ${CMAKE_SOURCE_DIR})
set_library_env(SceneAlignmentPhysicalBounds)
set_perastage_test_labels(SceneAlignmentPhysicalBounds LAYER standard-strict DOMAINS integration command geometry)
add_bash_policy_test(SceneAlignmentBoundary ${CMAKE_SOURCE_DIR}/tests/check_scene_alignment_boundary.sh LABELS standard-strict architecture command)

add_executable(scene_work_plane_test scene_work_plane_test.cpp
    ../viewer3d/interaction/selection_drag_math.cpp)
target_include_directories(scene_work_plane_test PRIVATE ../viewer3d)
target_link_libraries(scene_work_plane_test PRIVATE perastage_scene_alignment)
add_test(NAME SceneWorkPlane COMMAND scene_work_plane_test)
set_perastage_test_labels(SceneWorkPlane LAYER standard-strict DOMAINS unit geometry gui)

# Drive the production native application on a clean, fixed-size X11 display.
if(UNIX AND NOT APPLE AND PERASTAGE_XVFB_RUN)
    add_test(NAME NativeLayoutAlignmentSmoke
        COMMAND "${PERASTAGE_XVFB_RUN}" -a -s "-screen 0 1600x1000x24"
        "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/native_layout_alignment_smoke.py"
        --app "$<TARGET_FILE:${PROJECT_NAME}>")
    set_tests_properties(NativeLayoutAlignmentSmoke PROPERTIES
        SKIP_RETURN_CODE 77 TIMEOUT 180 RESOURCE_LOCK native_layout_alignment)
    set_perastage_test_labels(NativeLayoutAlignmentSmoke LAYER standard-strict DOMAINS layout gui project)
    set_library_env(NativeLayoutAlignmentSmoke)
    add_test(NAME NativeDimensionsSmoke
        COMMAND "${PERASTAGE_XVFB_RUN}" -a -s "-screen 0 1600x1000x24"
        "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/native_dimensions_smoke.py"
        --app "$<TARGET_FILE:${PROJECT_NAME}>")
    set_tests_properties(NativeDimensionsSmoke PROPERTIES
        SKIP_RETURN_CODE 77 TIMEOUT 120 RESOURCE_LOCK native_layout_alignment)
    set_perastage_test_labels(NativeDimensionsSmoke LAYER standard-strict DOMAINS gui project viewer2d)
    set_library_env(NativeDimensionsSmoke)
endif()

add_bash_policy_test(ViewportContextMenuBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_viewport_context_menu_boundary.sh
    LABELS "standard-strict;architecture;gui;viewer2d;viewer3d")
set_perastage_test_labels(Viewer3DContextMenuModel LAYER unit DOMAINS viewer2d viewer3d gui)

add_executable(scene_property_schema_test scene_property_schema_test.cpp)
target_link_libraries(scene_property_schema_test PRIVATE
                      perastage_scene_properties perastage_table_schema)
add_test(NAME ScenePropertySchema COMMAND scene_property_schema_test)

add_executable(scene_object_properties_test scene_object_properties_test.cpp)
target_link_libraries(scene_object_properties_test PRIVATE perastage_scene_properties)
add_test(NAME SceneObjectProperties COMMAND scene_object_properties_test)
set_perastage_test_labels(SceneObjectProperties LAYER standard-strict DOMAINS unit mvr gui)

add_executable(table_presentation_settings_test table_presentation_settings_test.cpp)
target_link_libraries(table_presentation_settings_test PRIVATE perastage_table_presentation)
add_test(NAME TablePresentationSettings COMMAND table_presentation_settings_test)

add_executable(scene_organization_test scene_organization_test.cpp
    ../core/hoist_weight_distribution.cpp
    ../core/rigging_extra_weight_settings.cpp)
target_include_directories(scene_organization_test PRIVATE ../third_party)
target_link_libraries(scene_organization_test PRIVATE
    perastage_scene_organization perastage_uuid)
add_test(NAME SceneOrganization COMMAND scene_organization_test)
set_perastage_test_labels(SceneOrganization LAYER standard-strict DOMAINS unit mvr gui)

add_executable(scene_access_test scene_access_test.cpp)
target_link_libraries(scene_access_test PRIVATE perastage_scene_organization)
add_test(NAME SceneAccess COMMAND scene_access_test)
set_perastage_test_labels(SceneAccess LAYER standard-strict DOMAINS unit mvr)
add_bash_policy_test(SceneAccessBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_scene_access_boundary.sh
    LABELS "standard-strict;architecture;project")

add_bash_policy_test(FixtureFocusPoseBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_fixture_pose_boundary.sh
    LABELS "standard-strict;architecture;geometry;gdtf")

add_executable(layout_scale_annotation_test layout_scale_annotation_test.cpp)
target_include_directories(layout_scale_annotation_test PRIVATE ../core ../core/layouts ../core/print)
add_test(NAME LayoutScaleAnnotation COMMAND layout_scale_annotation_test)
set_tests_properties(LayoutScaleAnnotation PROPERTIES LABELS "layout;unit")
add_bash_policy_test(LayoutScaleCompositionBoundary
    ${CMAKE_CURRENT_SOURCE_DIR}/check_layout_scale_composition_boundary.sh
    LABELS "architecture;layout;pdf")

add_executable(update_channel_test update_channel_test.cpp build_info_stub.cpp
               ../gui/update/app_update_service.cpp ../gui/update/update_channel.cpp)
target_include_directories(update_channel_test PRIVATE ../gui ../core ../third_party)
target_link_libraries(update_channel_test PRIVATE CURL::libcurl)
add_test(NAME UpdateChannel COMMAND update_channel_test)

add_executable(background_tasks_test background_tasks_test.cpp)
target_include_directories(background_tasks_test PRIVATE ../core)
target_compile_features(background_tasks_test PRIVATE cxx_std_20)
target_link_libraries(background_tasks_test PRIVATE Threads::Threads)
add_test(NAME BackgroundTasksLifecycle COMMAND background_tasks_test)
set_tests_properties(BackgroundTasksLifecycle PROPERTIES TIMEOUT 20)

add_executable(archive_safety_test archive_safety_test.cpp)
target_include_directories(archive_safety_test PRIVATE ../core)
target_link_libraries(archive_safety_test PRIVATE ${wxWidgets_LIBRARIES})
target_compile_features(archive_safety_test PRIVATE cxx_std_20)
add_test(NAME ArchiveSafety COMMAND archive_safety_test)
set_tests_properties(ArchiveSafety PROPERTIES LABELS "zip;core" TIMEOUT 20)
add_bash_policy_test(ArchiveSafetyBoundary
                     "${CMAKE_CURRENT_SOURCE_DIR}/check_archive_safety_boundary.sh"
                     LABELS architecture core mvr zip)

add_executable(linear_dimension_test linear_dimension_test.cpp ../core/units/units.cpp)
target_include_directories(linear_dimension_test PRIVATE ../core ../third_party)
add_test(NAME LinearDimension COMMAND linear_dimension_test)
