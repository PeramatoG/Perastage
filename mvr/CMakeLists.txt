add_library(perastage_gdtf_matching STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_catalog_matcher.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_candidate_ranking.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_patch_evidence.cpp
)
target_compile_features(perastage_gdtf_matching PUBLIC cxx_std_20)
target_include_directories(perastage_gdtf_matching PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_library(perastage_mvr_read STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_package.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/recovery_profile.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_reference_resolver.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_reference_repair.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_reference_repair.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_retained_reference_repair.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_resource_resolver.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_scene_resource_lookup.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_scene_resource_lookup.cpp

    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_resource_ownership.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_read_service.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_fixture_addresses.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_matrix_precision.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_symdef_reader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_symdef_preservation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_model_dependencies.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_model_resource_closure.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_model_resource_closure.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_identifier_preservation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_class_preservation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_standard_preservation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_binding_content.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_fixture_planning_metadata.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_fixture_planning_metadata.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_publication_text.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_publication_repair.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_publication_repair.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_publication_resource_repair.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_publication_source_repair.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_publication_symbol_repair.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_publication_class_repair.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_publication_topology_repair.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_source_recovery.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_source_recovery.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_source_structure_service.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_source_structure_internal.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_source_structure_capture.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_source_structure_projection.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_source_structure_merge.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_source_structure_edits.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_standard_field_projection.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_standard_field_projection.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_canonical_resource_proof.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_truss_address_preservation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_focus_validation.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_scene_node_reader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_video_device_reader.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_scene_node_reader_neutral.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_scene_node_reader_support.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/primitive_model_resources.cpp
)
target_compile_features(perastage_mvr_read PUBLIC cxx_std_20)
target_include_directories(perastage_mvr_read
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
    PRIVATE ${CMAKE_SOURCE_DIR}/core ${CMAKE_SOURCE_DIR}/viewer3d
            ${CMAKE_SOURCE_DIR}/third_party
)
target_link_libraries(perastage_mvr_read
    PUBLIC perastage_uuid perastage_runtime_storage perastage_layer_identity
           perastage_gdtf_matching
    PRIVATE perastage_mvr_core_support perastage_mvr_scene_model perastage_gdtf_read
            perastage_fixture_network
            perastage_inspection_validation tinyxml2::tinyxml2 ${_wx_base_libs}
)

target_link_libraries(${PROJECT_NAME} PRIVATE perastage_mvr_read)

add_library(perastage_mvr_import_application_read STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_application_read_services.cpp
)
target_compile_features(perastage_mvr_import_application_read PUBLIC cxx_std_20)
target_include_directories(perastage_mvr_import_application_read
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
    PRIVATE ${CMAKE_SOURCE_DIR}/core ${CMAKE_SOURCE_DIR}/viewer3d
)
target_link_libraries(perastage_mvr_import_application_read
    PUBLIC perastage_mvr_read
)
target_link_libraries(${PROJECT_NAME} PRIVATE
    perastage_mvr_import_application_read
)

add_library(perastage_mvr_export STATIC
    ${PERASTAGE_GENERATED_BUILD_INFO_CPP}
    ${CMAKE_SOURCE_DIR}/core/gdtf_canonicalizer.cpp
    ${CMAKE_SOURCE_DIR}/core/gdtf_mutation_audit.cpp
    ${CMAKE_SOURCE_DIR}/core/mvr_identity_recovery.cpp
    ${CMAKE_SOURCE_DIR}/core/scene_transform_integrity.cpp
    ${CMAKE_SOURCE_DIR}/core/truss_gdtf_builder.cpp
    ${CMAKE_SOURCE_DIR}/core/geometry_bounds_resolver.cpp
    ${CMAKE_SOURCE_DIR}/core/truss_dimension_resolution.cpp
    ${CMAKE_SOURCE_DIR}/viewer3d/loader3ds.cpp
    ${CMAKE_SOURCE_DIR}/viewer3d/loaderglb.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvrexporter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_export_archive_writer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_export_transport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_export_resource_collection.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_export_gdtf_resources.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_xml_document_writer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_xml_extension_writer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_xml_scene_object_writer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_export_preparation.cpp
)
target_compile_features(perastage_mvr_export PUBLIC cxx_std_20)
target_include_directories(perastage_mvr_export
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
    PRIVATE ${CMAKE_SOURCE_DIR}/core ${CMAKE_SOURCE_DIR}/viewer3d
            ${CMAKE_SOURCE_DIR}/third_party
)
target_link_libraries(perastage_mvr_export
    PRIVATE perastage_project_archive_publication
    PUBLIC perastage_mvr_core_support perastage_runtime_storage
    PRIVATE perastage_gdtf_filename_policy perastage_gdtf_read
            perastage_layer_validation perastage_mvr_read tinyxml2::tinyxml2
            ${wxWidgets_LIBRARIES}
)

add_library(perastage_external_scene_workflow STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/external_scene_workflow.cpp
)
target_compile_features(perastage_external_scene_workflow PUBLIC cxx_std_20)
target_include_directories(perastage_external_scene_workflow
    PUBLIC ${CMAKE_SOURCE_DIR}/core
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/models
)
target_link_libraries(perastage_external_scene_workflow PUBLIC
    perastage_command_text_processor perastage_mvr_export perastage_mvr_read
)
target_link_libraries(${PROJECT_NAME} PRIVATE perastage_mvr_export)

target_sources(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/gdtf_catalog_parser.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvrimporter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_application_read_services.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_project_application.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_project_application.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_resource_resolver.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_reference_resolver.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_import_types.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_read_service.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_scene_node_reader.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_scene_node_reader_detail.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_scene_node_reader_neutral.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_merge_analyzer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_merge_applier.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvr_merge_resource_rewriter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvrscenemerger.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/mvrexporter_application.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_commit.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_dns_names.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_import.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_mdns_discovery.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_mdns_cache.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_mdns_service.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_network_interfaces.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_remote_station.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_station_registry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_tcp_client.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_transport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_message.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_packet.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_publication_policy.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_service.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_settings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/xchange/mvr_xchange_tcp_server.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE ws2_32 iphlpapi)
endif()

if(PERASTAGE_ENABLE_MVR_XCHANGE_MDNS)
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        PERASTAGE_MVR_XCHANGE_ENABLE_MDNS=1
    )
    target_link_libraries(${PROJECT_NAME} PRIVATE mdns::mdns)
endif()
