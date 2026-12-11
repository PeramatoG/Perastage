option(PERASTAGE_ENABLE_COMPILER_WARNINGS "Enable additional warnings for Perastage targets" OFF)
option(PERASTAGE_ENABLE_SANITIZERS "Instrument Perastage targets with Linux Clang ASan and UBSan" OFF)

if(PERASTAGE_ENABLE_SANITIZERS)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR
       NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR
       (CMAKE_C_COMPILER_LOADED AND NOT CMAKE_C_COMPILER_ID STREQUAL "Clang"))
        message(FATAL_ERROR "Perastage sanitizers require Clang on Linux")
    endif()
    if(CMAKE_CONFIGURATION_TYPES OR NOT CMAKE_BUILD_TYPE MATCHES "^(Debug|RelWithDebInfo)$")
        message(FATAL_ERROR "Use a single-config Debug or RelWithDebInfo sanitizer build")
    endif()
endif()

function(perastage_configure_diagnostics directory)
    get_property(targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(target IN LISTS targets)
        get_target_property(kind "${target}" TYPE)
        if(NOT kind MATCHES "^(EXECUTABLE|(STATIC|SHARED|MODULE|OBJECT)_LIBRARY)$")
            continue()
        endif()
        if(PERASTAGE_ENABLE_COMPILER_WARNINGS)
            target_compile_options("${target}" PRIVATE
                $<$<COMPILE_LANG_AND_ID:C,MSVC>:/W4>
                $<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/W4>
                "$<$<COMPILE_LANG_AND_ID:C,GNU,Clang,AppleClang>:-Wall;-Wextra>"
                "$<$<COMPILE_LANG_AND_ID:CXX,GNU,Clang,AppleClang>:-Wall;-Wextra>")
        endif()
        if(PERASTAGE_ENABLE_SANITIZERS)
            target_compile_options("${target}" PRIVATE
                "$<$<COMPILE_LANGUAGE:C,CXX>:-fsanitize=address,undefined;-fno-sanitize-recover=all;-fno-omit-frame-pointer;-g1>")
            if(kind MATCHES "^(EXECUTABLE|(SHARED|MODULE)_LIBRARY)$")
                target_link_options("${target}" PRIVATE -fsanitize=address,undefined)
            endif()
        endif()
    endforeach()
    get_property(children DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
    foreach(child IN LISTS children)
        if(NOT child MATCHES "/(third_party|_deps)(/|$)")
            perastage_configure_diagnostics("${child}")
        endif()
    endforeach()
endfunction()

if(PERASTAGE_ENABLE_COMPILER_WARNINGS OR PERASTAGE_ENABLE_SANITIZERS)
    perastage_configure_diagnostics("${PROJECT_SOURCE_DIR}")
endif()
