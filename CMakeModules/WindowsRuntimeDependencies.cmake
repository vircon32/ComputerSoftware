# This CMake script is used by the builds of emulator and dev tools
# under Windows to find the required DLLs from the build environment
# and copy them into the install directory

if(MINGW AND NOT DEFINED CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL)
    set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL objdump)
endif()

get_filename_component(TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
file(TO_CMAKE_PATH "$ENV{SystemRoot}" WINDOWS_DIR)
string(REPLACE "/" "[/\\\\]" WINDOWS_DIR_REGEX "${WINDOWS_DIR}")

# Windows system paths can contain either separator on older CMake versions.
set(WINDOWS_RUNTIME_OPTIONS
    DIRECTORIES "${TOOLCHAIN_BIN}"
    PRE_EXCLUDE_REGEXES "^(api|ext)-ms-"
    POST_EXCLUDE_REGEXES "^${WINDOWS_DIR_REGEX}[/\\\\]")

install(CODE [[
    if(POLICY CMP0207)
        cmake_policy(SET CMP0207 NEW)
    endif()
]] COMPONENT binaries)
