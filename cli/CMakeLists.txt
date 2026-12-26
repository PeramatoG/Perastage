add_library(perastage_cli_support STATIC)
target_sources(perastage_cli_support PRIVATE
    capabilities_command.cpp capabilities_command.h
    cli_runner.cpp cli_runner.h
    inspect_command.cpp inspect_command.h
    inspection_outcome.cpp inspection_outcome.h
    live_command.cpp live_command.h
    scene_command.cpp scene_command.h
    inspection_text_formatter.cpp inspection_text_formatter.h)
target_compile_features(perastage_cli_support PUBLIC cxx_std_20)
target_include_directories(perastage_cli_support
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE "${CMAKE_SOURCE_DIR}/core" "${CMAKE_SOURCE_DIR}/third_party")
target_compile_definitions(perastage_cli_support PRIVATE
    PERASTAGE_CLI_VERSION="${PROJECT_VERSION}")
target_link_libraries(perastage_cli_support PUBLIC
    perastage_capability_serialization
    perastage_inspection_gdtf
    perastage_inspection_mvr
    perastage_inspection_resource
    perastage_inspection_report_serialization)
target_link_libraries(perastage_cli_support PUBLIC perastage_local_ipc)
target_link_libraries(perastage_cli_support PUBLIC
    perastage_command_serialization
    perastage_external_scene_workflow)

add_executable(perastage_cli)
target_sources(perastage_cli PRIVATE main.cpp)
target_compile_features(perastage_cli PRIVATE cxx_std_20)
target_link_libraries(perastage_cli PRIVATE perastage_cli_support)
set_target_properties(perastage_cli PROPERTIES OUTPUT_NAME "perastage-cli")
if(WIN32)
    target_sources(perastage_cli PRIVATE windows_mcp_launcher.h)
    perastage_add_windows_manifest(perastage_cli
        "${CMAKE_SOURCE_DIR}/resources/perastage-cli.exe.manifest.in")
endif()
