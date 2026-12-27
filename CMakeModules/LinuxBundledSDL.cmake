# The Ubuntu 24.04 release workflows build SDL3 and sdl2-compat into
# SDL_BUNDLE_DIR. Use that prefix to find SDL at build time, then install
# both libraries and their licenses in each package. The executables use
# a relative runtime search path to load the libraries from their lib folder.
list(PREPEND CMAKE_PREFIX_PATH "${SDL_BUNDLE_DIR}")
set(CMAKE_INSTALL_RPATH "$ORIGIN/lib")

function(install_bundled_sdl destination)
    foreach(library IN ITEMS libSDL2-2.0.so.0 libSDL3.so.0)
        file(REAL_PATH "${SDL_BUNDLE_DIR}/lib/${library}" library_file)
        install(FILES "${library_file}" DESTINATION "${destination}/lib"
            RENAME "${library}" COMPONENT binaries)
    endforeach()

    foreach(package IN ITEMS SDL3 sdl2-compat)
        install(FILES "${SDL_BUNDLE_DIR}/share/licenses/${package}/LICENSE.txt"
            DESTINATION "${destination}/licenses/${package}")
    endforeach()
endfunction()
