add_library(perastage_typography STATIC typography/font_metrics.cpp typography/glyph_outline.cpp
    typography/font_resources.cpp typography/system_font_paths.cpp
    typography/system_font_discovery.cpp typography/system_font_resource.cpp typography/system_font_cache.cpp
    typography/font_reference.cpp typography/composition.cpp typography/unicode_shaping.cpp typography/text_block.cpp)
target_include_directories(perastage_typography PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(perastage_typography PUBLIC cxx_std_20)
target_link_libraries(perastage_typography PRIVATE harfbuzz::harfbuzz Freetype::Freetype ICU::uc ICU::i18n)
if(WIN32)
    target_link_libraries(perastage_typography PRIVATE dwrite)
elseif(APPLE)
    target_link_libraries(perastage_typography PRIVATE "${PERASTAGE_CORETEXT}" "${PERASTAGE_COREFOUNDATION}")
else()
    target_link_libraries(perastage_typography PRIVATE Fontconfig::Fontconfig)
endif()
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_typography)

add_library(perastage_project_archive_publication STATIC
    project_archive_publication.h project_archive_publication.cpp)
target_include_directories(perastage_project_archive_publication PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(perastage_project_archive_publication PUBLIC cxx_std_20)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_project_archive_publication)

add_library(perastage_project_recovery STATIC
    project_recovery.h project_recovery_scene.cpp project_recovery_assets.cpp)
target_include_directories(perastage_project_recovery PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/models PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_compile_features(perastage_project_recovery PUBLIC cxx_std_20)
target_link_libraries(perastage_project_recovery PRIVATE perastage_mvr_read perastage_runtime_storage)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_project_recovery)

add_library(perastage_legend_composition STATIC
    preference_draft.h layouts/PhysicalViewport.h layouts/PageOutputMapping.h layouts/EventTableComposition.h layouts/EventTableComposition.cpp
    layouts/DocumentComposition.h layouts/LegendComposition.h
    layouts/LegendComposition.cpp layouts/LegendContent.h layouts/LegendContent.cpp)
target_include_directories(perastage_legend_composition PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/print)
target_compile_features(perastage_legend_composition PUBLIC cxx_std_20)
target_link_libraries(perastage_legend_composition PUBLIC perastage_typography)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_legend_composition)

add_library(perastage_mvr_core_support STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/fixture_visual_color.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_fixture_category.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/scene_grouping.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/utf8_utils.cpp
)

add_library(perastage_project_fixture_symbols STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/project_fixture_symbols.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/project_fixture_symbol_migration.cpp
)
target_compile_features(perastage_project_fixture_symbols PUBLIC cxx_std_20)
target_include_directories(perastage_project_fixture_symbols PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
    PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(perastage_project_fixture_symbols PUBLIC perastage_uuid
    PRIVATE tinyxml2::tinyxml2 perastage_gdtf_read ${_wx_base_libs})
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_project_fixture_symbols)

add_library(perastage_layer_identity STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/layer_identity.cpp
)
target_compile_features(perastage_layer_identity PUBLIC cxx_std_20)
target_include_directories(perastage_layer_identity PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
)
target_link_libraries(perastage_layer_identity PUBLIC perastage_uuid)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_layer_identity)

add_library(perastage_layer_validation STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/layer_validation.cpp
)
target_compile_features(perastage_layer_validation PUBLIC cxx_std_20)
target_include_directories(perastage_layer_validation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
)
target_link_libraries(perastage_layer_validation PUBLIC
    perastage_mvr_core_support perastage_layer_identity
)
target_compile_features(perastage_mvr_core_support PUBLIC cxx_std_20)
target_include_directories(perastage_mvr_core_support
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
)
target_link_libraries(perastage_mvr_core_support
    PUBLIC perastage_uuid perastage_layer_identity
    PRIVATE tinyxml2::tinyxml2 ${_wx_base_libs}
)

add_library(perastage_scene_node_operations STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/scene_node_operations.cpp
)

add_library(perastage_scene_object_truss_converter STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/scene_object_truss_converter.cpp
)
target_compile_features(perastage_scene_object_truss_converter PUBLIC cxx_std_20)
target_include_directories(perastage_scene_object_truss_converter PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
)
target_link_libraries(perastage_scene_object_truss_converter
    PUBLIC perastage_mvr_core_support
)
target_compile_features(perastage_scene_node_operations PUBLIC cxx_std_20)
target_include_directories(perastage_scene_node_operations
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
)
target_link_libraries(perastage_scene_node_operations
    PUBLIC perastage_mvr_core_support
)

add_library(perastage_inspection_core STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/inspection_contract.cpp
)

add_library(perastage_command_core STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_contract.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_mutation_transaction.cpp
)

add_library(perastage_query_core STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/query/scene_query.cpp
)
add_library(perastage_local_ipc STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/local_ipc/credential.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/local_ipc/local_ipc_contract.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/local_ipc/local_ipc_transport.cpp
)
target_compile_features(perastage_local_ipc PUBLIC cxx_std_20)
target_include_directories(perastage_local_ipc
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
if(WIN32)
  target_link_libraries(perastage_local_ipc PUBLIC ws2_32 bcrypt advapi32)
elseif(NOT APPLE)
  find_package(OpenSSL REQUIRED COMPONENTS Crypto)
  target_link_libraries(perastage_local_ipc PUBLIC OpenSSL::Crypto)
endif()

add_library(perastage_osc_transport STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/osc/osc_message.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/osc/osc_udp_transport.cpp
)
target_compile_features(perastage_osc_transport PUBLIC cxx_std_20)
target_include_directories(perastage_osc_transport PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
if(WIN32)
  target_link_libraries(perastage_osc_transport PUBLIC ws2_32)
endif()

add_library(perastage_osc_command_adapter STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/osc/osc_command_adapter.cpp
)
target_compile_features(perastage_osc_command_adapter PUBLIC cxx_std_20)
target_include_directories(perastage_osc_command_adapter PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
)
target_link_libraries(perastage_osc_command_adapter PUBLIC
    perastage_osc_transport
    perastage_command_selection
    perastage_command_transform
)

add_library(perastage_capability_core STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/capability/capability_catalog.cpp
)
target_compile_features(perastage_capability_core PUBLIC cxx_std_20)
target_include_directories(perastage_capability_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

add_library(perastage_capability_serialization STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/capability/capability_json_serializer.cpp
)
target_compile_features(perastage_capability_serialization PUBLIC cxx_std_20)
target_include_directories(perastage_capability_serialization
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_SOURCE_DIR}/third_party
)
target_link_libraries(perastage_capability_serialization PUBLIC
    perastage_capability_core
)
target_compile_features(perastage_query_core PUBLIC cxx_std_20)
target_include_directories(perastage_query_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/models
)
target_compile_features(perastage_command_core PUBLIC cxx_std_20)
target_include_directories(perastage_command_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/models
)

add_library(perastage_command_transform STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/position_selection.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/units/units.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_transform.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_transform_apply.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_transform_batch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_transform_batch_validation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_transform_batch_state.cpp
)

add_library(perastage_command_selection STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_selection.cpp
)
add_library(perastage_command_scene_tools STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_scene_tools.cpp
)
target_compile_features(perastage_command_scene_tools PUBLIC cxx_std_20)
target_include_directories(perastage_command_scene_tools PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
)
target_link_libraries(perastage_command_scene_tools PUBLIC
    perastage_command_core
    perastage_mvr_core_support
    perastage_scene_node_operations
    perastage_scene_object_truss_converter
)
target_compile_features(perastage_command_selection PUBLIC cxx_std_20)
target_include_directories(perastage_command_selection PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/models
)
target_link_libraries(perastage_command_selection
    PUBLIC perastage_command_core perastage_mvr_core_support
)
target_compile_features(perastage_command_transform PUBLIC cxx_std_20)
target_include_directories(perastage_command_transform PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/models
)
target_link_libraries(perastage_command_transform
    PUBLIC perastage_command_core perastage_mvr_core_support
)

add_library(perastage_command_text_parser STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_text_parser.cpp
)
target_compile_features(perastage_command_text_parser PUBLIC cxx_std_20)
target_include_directories(perastage_command_text_parser PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_command_text_parser
    PUBLIC perastage_command_core
)

add_library(perastage_command_transform_text_adapter STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_transform_text_adapter.cpp
)

add_library(perastage_command_selection_text_adapter STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_selection_text_adapter.cpp
)
add_library(perastage_command_text_processor STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_text_processor.cpp
)
target_compile_features(perastage_command_selection_text_adapter PUBLIC cxx_std_20)
target_include_directories(perastage_command_selection_text_adapter PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_command_selection_text_adapter
    PUBLIC perastage_command_text_parser perastage_command_selection
)
target_compile_features(perastage_command_transform_text_adapter PUBLIC cxx_std_20)
target_include_directories(perastage_command_transform_text_adapter PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_command_transform_text_adapter
    PUBLIC perastage_command_text_parser perastage_command_transform
)
target_compile_features(perastage_command_text_processor PUBLIC cxx_std_20)
target_include_directories(perastage_command_text_processor PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/models
)
target_link_libraries(perastage_command_text_processor PUBLIC
    perastage_command_text_parser
    perastage_command_selection_text_adapter
    perastage_command_transform_text_adapter
)

add_library(perastage_command_serialization STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/command/command_json_serializer.cpp
)
target_compile_features(perastage_command_serialization PUBLIC cxx_std_20)
target_include_directories(perastage_command_serialization
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_SOURCE_DIR}/third_party
)
target_link_libraries(perastage_command_serialization
    PUBLIC perastage_command_core
)

add_library(perastage_live_catalog STATIC
    gdtf/live_catalog.cpp gdtf/live_catalog_job.cpp
    gdtf_catalog_browser_model.cpp live/live_catalog_adapter.cpp)
target_include_directories(perastage_live_catalog PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(perastage_live_catalog PUBLIC perastage_capability_core
    perastage_local_ipc perastage_gdtf_matching)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_live_catalog)

add_library(perastage_command_dmx STATIC
    command/command_dmx.cpp command/profile_replacement.cpp autopatcher.cpp patchmanager.cpp)
target_link_libraries(perastage_command_dmx PUBLIC perastage_command_core perastage_dmx_patch)
add_library(perastage_live_request_executor STATIC
    live/live_profile_replacement.cpp
    live/live_profile_replacement.cpp
    live/live_profile_replacement.cpp
    live/live_profile_replacement.cpp
    live/live_profile_replacement.cpp
    live/live_profile_replacement.cpp
    live/live_profile_replacement.cpp
    live/live_dmx_adapter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/live/live_request_executor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/live/live_query_adapter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/live/live_selection_adapter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/live/live_transform_batch_adapter.cpp
)
target_compile_features(perastage_live_request_executor PUBLIC cxx_std_20)
target_include_directories(perastage_live_request_executor
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
    PRIVATE ${CMAKE_SOURCE_DIR}/third_party
)
target_link_libraries(perastage_live_request_executor PUBLIC
    perastage_command_dmx
    perastage_capability_core
    perastage_local_ipc
    perastage_query_core
    perastage_command_serialization
    perastage_command_text_processor
    perastage_command_selection
    perastage_command_transform
)

file(READ "${CMAKE_SOURCE_DIR}/resources/standards/gdtf/1.2/gdtf.xsd"
     PERASTAGE_GDTF_12_XSD)
file(READ "${CMAKE_SOURCE_DIR}/resources/standards/mvr/1.6/mvr.xsd"
     PERASTAGE_MVR_16_XSD)
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/standard_schemas.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/standard_schemas.h
    @ONLY
)
add_library(perastage_inspection_validation STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/xml_schema_validation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/inspection_report_aggregation.cpp
)
target_compile_features(perastage_inspection_validation PUBLIC cxx_std_20)
target_include_directories(perastage_inspection_validation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated
)
target_link_libraries(perastage_inspection_validation
    PUBLIC perastage_inspection_core
    PRIVATE LibXml2::LibXml2
)

target_compile_features(perastage_inspection_core PUBLIC cxx_std_20)
target_include_directories(perastage_inspection_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

add_library(perastage_inspection_serialization STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/inspection_json_serializer.cpp
)

target_compile_features(perastage_inspection_serialization PUBLIC cxx_std_20)
target_include_directories(perastage_inspection_serialization
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_SOURCE_DIR}/third_party
)
target_link_libraries(perastage_inspection_serialization
    PUBLIC perastage_inspection_core
)

add_library(perastage_archive_zip_directory STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/archive_zip_directory.cpp
)

add_library(perastage_archive_zip_entry_reader STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/archive_resource_limits.h
    ${CMAKE_CURRENT_SOURCE_DIR}/archive_staging_directory.h
    ${CMAKE_CURRENT_SOURCE_DIR}/archive_zip_transfer.h
    ${CMAKE_CURRENT_SOURCE_DIR}/archive_zip_entry_reader.cpp
)

add_library(perastage_runtime_storage STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/diagnostics/DiagnosticPaths.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/filesystem_path_utils.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/logger.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime_storage.cpp
)
target_compile_features(perastage_runtime_storage PUBLIC cxx_std_20)
target_include_directories(perastage_runtime_storage PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/diagnostics
)

target_compile_features(perastage_archive_zip_directory PUBLIC cxx_std_20)
target_include_directories(perastage_archive_zip_directory PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(perastage_archive_zip_entry_reader PUBLIC cxx_std_20)
target_include_directories(perastage_archive_zip_entry_reader PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_archive_zip_entry_reader PRIVATE ${_wx_base_libs})

add_library(perastage_inspection_package STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/package_inspection.cpp
)

add_library(perastage_inspection_resource STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/resource_inspection.cpp
)

add_library(perastage_inspection_gdtf_byte_source STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/gdtf_byte_source.cpp
)
target_compile_features(perastage_inspection_gdtf_byte_source PUBLIC cxx_std_20)
target_include_directories(perastage_inspection_gdtf_byte_source PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_inspection_gdtf_byte_source
    PRIVATE perastage_runtime_storage
)

add_library(perastage_gdtf_read STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_archive_reader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_description_reader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_thumbnail.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/gdtf_model_svg_inspection.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_power_reader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/gdtf_document.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/gdtf_color_cie.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/gdtf_channel_footprint.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/gdtf_mode_channel_browser.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/gdtf_wheel_catalog.cpp
)

target_compile_features(perastage_gdtf_read PUBLIC cxx_std_20)
target_include_directories(perastage_gdtf_read PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_gdtf_read
    PUBLIC perastage_archive_zip_directory
    PRIVATE perastage_runtime_storage tinyxml2::tinyxml2 ${_wx_base_libs}
)

add_library(perastage_fixture_network STATIC fixture_network_reference.cpp)
target_compile_features(perastage_fixture_network PUBLIC cxx_std_20)
target_include_directories(perastage_fixture_network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(perastage_fixture_network
    PUBLIC perastage_gdtf_read PRIVATE tinyxml2::tinyxml2)
target_link_libraries(${PROJECT_NAME} PRIVATE
    perastage_fixture_network
)

add_library(perastage_inspection_gdtf STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/gdtf_inspection.cpp
)

add_library(perastage_inspection_mvr STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/mvr_inspection.cpp
)

target_compile_features(perastage_inspection_mvr PUBLIC cxx_std_20)
target_include_directories(perastage_inspection_mvr
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_SOURCE_DIR}/models ${CMAKE_SOURCE_DIR}/mvr
)
target_link_libraries(perastage_inspection_mvr
    PUBLIC perastage_inspection_core perastage_inspection_package
           perastage_inspection_validation
           perastage_mvr_read
)

target_compile_features(perastage_inspection_gdtf PUBLIC cxx_std_20)
target_include_directories(perastage_inspection_gdtf PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_inspection_gdtf
    PUBLIC perastage_inspection_core perastage_inspection_package
           perastage_inspection_validation
           perastage_gdtf_read
    PRIVATE perastage_inspection_gdtf_byte_source
)

target_compile_features(perastage_inspection_resource PUBLIC cxx_std_20)
target_include_directories(perastage_inspection_resource PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_inspection_resource
    PUBLIC perastage_inspection_core perastage_inspection_package
    PRIVATE perastage_archive_zip_directory perastage_archive_zip_entry_reader
            perastage_gdtf_read perastage_inspection_gdtf_byte_source
)

add_library(perastage_inspection_nested_gdtf STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/nested_gdtf_inspection.cpp
)
target_compile_features(perastage_inspection_nested_gdtf PUBLIC cxx_std_20)
target_include_directories(perastage_inspection_nested_gdtf PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_inspection_nested_gdtf
    PUBLIC perastage_inspection_resource perastage_inspection_gdtf
)

target_compile_features(perastage_inspection_package PUBLIC cxx_std_20)
target_include_directories(perastage_inspection_package PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_inspection_package
    PUBLIC perastage_inspection_core
    PRIVATE perastage_archive_zip_directory
)

add_library(perastage_inspection_report_serialization STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/inspection/inspection_report_json_serializer.cpp
)
target_compile_features(perastage_inspection_report_serialization PUBLIC
    cxx_std_20
)
target_include_directories(perastage_inspection_report_serialization
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_SOURCE_DIR}/third_party
)
target_link_libraries(perastage_inspection_report_serialization
    PUBLIC perastage_inspection_serialization
           perastage_inspection_gdtf
           perastage_inspection_mvr
           perastage_inspection_resource
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    perastage_layer_validation
    perastage_gdtf_read
    perastage_runtime_storage
    perastage_scene_node_operations
)

add_library(perastage_gdtf_filename_policy STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_filename_policy.cpp
)
target_compile_features(perastage_gdtf_filename_policy PUBLIC cxx_std_20)
target_include_directories(perastage_gdtf_filename_policy PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_gdtf_filename_policy PUBLIC
    perastage_gdtf_read
)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_gdtf_filename_policy)

target_sources(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/performance_metrics.h
    ${CMAKE_CURRENT_SOURCE_DIR}/packaged_resource_identity.h
    ${CMAKE_CURRENT_SOURCE_DIR}/geometry_bounds_resolver.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layer_service.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/truss_dimension_resolution.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/active_dictionary_storage.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/autopatcher_defaults.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/patch/automatic_footprint.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/apppaths.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cache_paths.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cache_service.cpp ${CMAKE_CURRENT_SOURCE_DIR}/cache_limits.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/configmanager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/configmanager_scene_access.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/fixture_line_distribution.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/configservices.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/credentialstore.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/diagnostics/CrashHandler.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/diagnostics/DiagnosticLogger.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/diagnostics/DiagnosticReport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dictionary_bundle.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dictionary_duplicate.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dictionary_reset_service.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dictionary_snapshot_service.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/dummyprofilelibrary.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/file_import_utils.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/fixture_gdtf_derivative_contract.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/fixture_gdtf_derivative_publication.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtfdictionary.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_fixture_insertion_preparation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_metadata_summary.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/gdtf_dmx_inspector.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_catalog_service.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/live_catalog_rank.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mcp_installation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_download_workflow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_download_filename.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_canonicalizer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_document_mutation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_mutation_audit.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_mutation_policy.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/gdtf_edit_session.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/gdtf_editable_values.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/gdtf_editor_context.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/gdtf_field_registry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/project_fixture_gdtf_context.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/project_fixture_gdtf_apply_adapter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/project_truss_gdtf_context.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/project_truss_gdtf_apply_adapter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/standalone_gdtf_context.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/standalone_save.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf/editor/basic_definition.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtfnet.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/geometry/RdpSimplifier.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/guiconfigservices.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/hoistpresetlibrary.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/hoist_weight_distribution.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/library/library_bootstrap.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/localization/app_language.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/localization/localization_manager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layouts/LayoutCollection.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layouts/LayoutDefaultsLoader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layouts/LayoutDocumentEdit.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layouts/LayoutManagerDocumentEdit.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layouts/LayoutManager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layouts/LayoutImageResourceRegistry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layouts/LayoutLabelCommands.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layouts/LayoutTemplateSerializer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layouts/LayoutTemplatePackageService.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layouts/LayoutSelectionPolicy.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/layoutviewpresets.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/user_manual/console_help.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/user_manual/manual_resolver.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/markdown.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/magnet_snap.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_identity_recovery.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/truss_attachment_paths.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/platform_locale.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pdftext.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/print/PageSetup.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/print/Viewer2DPrintSettings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/projectutils.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/project_fixture_gdtf_consolidator.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/startup_profile.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/rigging_extra_weight_settings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/riderimporter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/native_pipe.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/stock_run.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/rider_fixture_resolution.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/rider_text_semantics.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/scene_clipboard.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/scene_transform_integrity.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/scenedatamanager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/simplecrypt.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/Symbol2DImageBuilder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/FixtureSymbolDiagnostics.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_availability.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_preparation_coordinator.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_preparation_requests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_resource_contract.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_resource_contract.h
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_preview_model.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_resolution.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_resolution.h
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/symbol_view_kind.h
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_resource_revision.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_svg_cache.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/project_fixture_symbol_runtime.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_application.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/fixture_symbol_state.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/standard_gdtf_svg.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/standard_gdtf_completion.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/SymbolGeometrySimplifier.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/Symbol2DSvg.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/Symbol2DSvg.h
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/Symbol2DBuilder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/symbols/PerastageSvgSymbol.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/trussdictionary.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/truss_asset_ingestion.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/truss_attachment_candidates.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/truss_screen_snap.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/truss_gdtf_builder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/trussloader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui_render_size.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/pixel_coordinate_math.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui_unit_utils.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/wx_path_utils.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/units/unit_label_utils.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/units/units.cpp
)

target_sources(perastage_uuid PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/uuidutils.cpp
)

target_include_directories(perastage_uuid PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# Embed the same one-channel XML that the deterministic package consumes.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PERASTAGE_DUMMY_GDTF_DESCRIPTION}")
file(READ "${PERASTAGE_DUMMY_GDTF_DESCRIPTION}" BASIC_DIMMER_XML)
configure_file(gdtf/basic_dimmer.h.in generated/basic_dimmer.h @ONLY)
set_source_files_properties(gdtf/editor/basic_definition.cpp TARGET_DIRECTORY ${PROJECT_NAME}
    PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/diagnostics
    ${CMAKE_CURRENT_SOURCE_DIR}/layouts
    ${CMAKE_CURRENT_SOURCE_DIR}/print
)

add_library(perastage_gdtf_publication_resources STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_publication_resources.cpp
)
target_compile_features(perastage_gdtf_publication_resources PUBLIC cxx_std_20)
target_include_directories(perastage_gdtf_publication_resources PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(perastage_gdtf_publication_resources
    PUBLIC perastage_gdtf_read tinyxml2::tinyxml2
)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_gdtf_publication_resources)

# Typed matching and decisions remain independent of toolkit-backed package I/O.
add_library(perastage_gdtf_resolution STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_resolution.cpp
)
target_compile_features(perastage_gdtf_resolution PUBLIC cxx_std_20)
target_include_directories(perastage_gdtf_resolution PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(perastage_gdtf_resolution PUBLIC perastage_gdtf_matching)

add_library(perastage_gdtf_resolution_resources STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_resolution_resources.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_automatic_mode.cpp
)
target_compile_features(perastage_gdtf_resolution_resources PUBLIC cxx_std_20)
target_include_directories(perastage_gdtf_resolution_resources PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(perastage_gdtf_resolution_resources
    PUBLIC perastage_gdtf_matching
    PRIVATE perastage_gdtf_read perastage_uuid
)
target_link_libraries(${PROJECT_NAME} PRIVATE
    perastage_gdtf_resolution perastage_gdtf_resolution_resources)

add_library(perastage_dmx_patch STATIC patch/dmx_patch_snapshot.cpp patch/interactive_patch.cpp patch/fixture_breaks.cpp)
target_compile_features(perastage_dmx_patch PUBLIC cxx_std_20)
target_include_directories(perastage_dmx_patch PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models)
target_link_libraries(perastage_dmx_patch PUBLIC perastage_mvr_core_support perastage_gdtf_read)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_dmx_patch)
add_library(perastage_scene_alignment STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/alignment_geometry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/scene_alignment.cpp)
target_compile_features(perastage_scene_alignment PUBLIC cxx_std_20)
target_include_directories(perastage_scene_alignment PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models)
target_link_libraries(perastage_scene_alignment PUBLIC perastage_command_transform)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_scene_alignment)
target_sources(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/scene_alignment_bounds.cpp)

add_library(perastage_table_schema STATIC tables/table_schema.cpp)
target_include_directories(perastage_table_schema PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(perastage_table_schema PUBLIC cxx_std_20)

add_library(perastage_table_presentation STATIC
    tables/table_presentation_settings.cpp tables/table_presentation_json.cpp
    tables/table_presets.cpp)
target_include_directories(perastage_table_presentation PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_compile_features(perastage_table_presentation PUBLIC cxx_std_20)
target_link_libraries(perastage_table_presentation PUBLIC perastage_table_schema
    PRIVATE perastage_mvr_core_support ICU::uc)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_table_presentation)

add_library(perastage_scene_properties STATIC
    properties/scene_properties.cpp
    properties/object_properties.cpp
    properties/object_property_values.cpp
    properties/scene_property_edits.cpp
)
target_include_directories(perastage_scene_properties PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models)
target_compile_features(perastage_scene_properties PUBLIC cxx_std_20)
target_link_libraries(perastage_scene_properties PUBLIC
    perastage_scene_node_operations perastage_layer_identity)
target_link_libraries(${PROJECT_NAME} PRIVATE
    perastage_table_schema perastage_scene_properties perastage_command_core)

add_library(perastage_scene_organization STATIC
    organization/scene_organization.cpp
    layouts/LayoutVisibility.cpp
    organization/scene_access.cpp
    organization/scene_access_persistence.cpp
    organization/scene_motion_preview.cpp
    organization/continuous_placement_scene.cpp)
target_include_directories(perastage_scene_organization PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
    PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_compile_features(perastage_scene_organization PUBLIC cxx_std_20)
target_link_libraries(perastage_scene_organization PUBLIC perastage_mvr_core_support
    PRIVATE tinyxml2::tinyxml2 perastage_uuid)
target_link_libraries(perastage_scene_properties PUBLIC perastage_scene_organization)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_scene_organization)

add_library(perastage_fixture_pose STATIC focus/fixture_pose.cpp)
target_compile_features(perastage_fixture_pose PUBLIC cxx_std_20)
target_include_directories(perastage_fixture_pose PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/models)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_fixture_pose)

add_library(perastage_scene_build STATIC
    command/scene_build.cpp
    command/build_organization.cpp
    live/scene_build.cpp
    library/scene_assets.cpp
    live/build_assets.cpp
    live/build_queries.cpp)
target_include_directories(perastage_scene_build PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(perastage_scene_build PUBLIC perastage_live_request_executor
    perastage_scene_properties perastage_capability_core perastage_gdtf_resolution_resources)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_scene_build)
