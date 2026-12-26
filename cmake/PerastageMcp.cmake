# The stdio adapter is a separate native executable, never a desktop dependency.
find_program(PERASTAGE_CARGO cargo REQUIRED)
find_program(PERASTAGE_RUSTC rustc REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(mcp_dir "${CMAKE_BINARY_DIR}/mcp")
set(mcp_manifest "${CMAKE_SOURCE_DIR}/tools/mcp/Cargo.toml")
set(mcp_binary "${mcp_dir}/release/perastage-mcp${CMAKE_EXECUTABLE_SUFFIX}")
set(mcp_notices "${mcp_dir}/MCP-NOTICES.txt")
add_custom_target(perastage_mcp ALL
    COMMAND "${PERASTAGE_CARGO}" build --release --locked --manifest-path "${mcp_manifest}" --target-dir "${mcp_dir}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/packaging/mcp_notices.py"
        "${PERASTAGE_CARGO}" "${PERASTAGE_RUSTC}" "${mcp_manifest}" "${mcp_notices}"
    BYPRODUCTS "${mcp_binary}" "${mcp_notices}"
    VERBATIM)
if(APPLE)
    set(mcp_dest "${PROJECT_NAME}.app/Contents/MacOS")
else()
    set(mcp_dest ".")
endif()
install(PROGRAMS "${mcp_binary}" DESTINATION "${mcp_dest}" COMPONENT MCP)
install(FILES "${mcp_notices}" DESTINATION "${PERASTAGE_INSTALL_ASSET_DEST}/licenses" COMPONENT MCP)
