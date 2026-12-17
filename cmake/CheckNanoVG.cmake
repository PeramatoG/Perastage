# Probe the imported target used by the viewer, including its transitive link dependencies.
include(CheckCXXSourceCompiles)
include(CMakePushCheckState)
function(perastage_check_nanovg)
    cmake_push_check_state(RESET)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE EXECUTABLE)
    set(CMAKE_REQUIRED_LIBRARIES nanovg::nanovg)
    # Classic installations can be replaced in place between configurations.
    unset(PERASTAGE_NANOVG_INDEXED_FONTS CACHE)
    check_cxx_source_compiles([=[
        #include <nanovg.h>
        int main() {
            return nvgCreateFontMemAtIndex(nullptr, "probe", nullptr, 0, 0, 1);
        }
    ]=] PERASTAGE_NANOVG_INDEXED_FONTS)
    cmake_pop_check_state()
    if(NOT PERASTAGE_NANOVG_INDEXED_FONTS)
        message(FATAL_ERROR
            "The selected NanoVG headers and library must provide nvgCreateFontMemAtIndex "
            "for indexed TTC fonts. Check nanovg_DIR or NANOVG_INCLUDE_DIR/NANOVG_LIBRARY. "
            "For classic vcpkg, install a compatible nanovg for the selected triplet "
            "(the project baseline uses 2026-02-19), then reconfigure. See CMake's configure log.")
    endif()
endfunction()
