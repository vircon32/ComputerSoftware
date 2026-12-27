# This CMake script is used by the builds of emulator and dev tools
# under Windows to find the required DLLs from the build environment
# and copy them into the install directory

if(MINGW AND NOT DEFINED CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL)
    set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL objdump)
endif()

get_filename_component(TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
set(WINDOWS_RUNTIME_DIRS "${TOOLCHAIN_BIN}")
if(TARGET SDL2::SDL2)
    get_target_property(SDL2_LIBRARY_TYPE SDL2::SDL2 TYPE)
    if(SDL2_LIBRARY_TYPE STREQUAL "SHARED_LIBRARY")
        list(PREPEND WINDOWS_RUNTIME_DIRS "$<TARGET_FILE_DIR:SDL2::SDL2>")
    endif()
endif()

file(TO_CMAKE_PATH "$ENV{SystemRoot}" WINDOWS_DIR)
string(REPLACE "/" "[/\\\\]" WINDOWS_DIR_REGEX "${WINDOWS_DIR}")

# Windows system paths can contain either separator on older CMake versions.
set(WINDOWS_RUNTIME_OPTIONS
    DIRECTORIES ${WINDOWS_RUNTIME_DIRS}
    PRE_EXCLUDE_REGEXES "^(api|ext)-ms-"
    POST_EXCLUDE_REGEXES "^${WINDOWS_DIR_REGEX}[/\\\\]")

install(CODE [[
    if(POLICY CMP0207)
        cmake_policy(SET CMP0207 NEW)
    endif()
]] COMPONENT binaries)

# sdl2-compat loads SDL3 dynamically, so add it to the dependency set explicitly.
function(install_sdl3_runtime destination)
    find_package(SDL3 CONFIG QUIET)
    if(TARGET SDL3::SDL3-shared)
        install(IMPORTED_RUNTIME_ARTIFACTS SDL3::SDL3-shared
            RUNTIME_DEPENDENCY_SET runtime_dependencies
            RUNTIME
            COMPONENT binaries
            DESTINATION ${destination})
    endif()
endfunction()
