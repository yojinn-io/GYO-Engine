# The sdl Plugin (config/plugins.csv, library_only): SDL3 for the sdl* Plugins,
# fetched with GYO's patches, and the target GYO::SDL they depend on
# (docs/architecture/target/v2/sdl.zh-Hant.md). The build layer adds this
# directory only when a configured product carries an sdl* Plugin or
# GYO_PLUGINS names one (Design Invariant SDL-2); without it SDL is neither
# downloaded nor built.
#
# SDL is linked by each sdl* Plugin's own target, PRIVATE, and only that
# Plugin's src/adapters/sdl/ and tests/adapters/sdl/ include SDL3/ (Design
# Invariant SDL-1). GYO::SDL itself carries no SDL: what the sdl* Plugins share
# (the window register, the clock pairing) is written in GYO's own words.
# GYO::SDLLog is the one thing shared that calls SDL: their adapters link it,
# PRIVATE, to have SDL's log written through Base::Log.
include(FetchContent)
find_package(Git REQUIRED)

# A static SDL: a product carries no SDL3 shared library next to its program,
# and Windows tests need no DLL search path. SDL's dynamic API stays compiled
# in, so a player can still point SDL3_DYNAMIC_API at another SDL3 build.
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_DISABLE_UNINSTALL ON CACHE BOOL "" FORCE)

# The release archive of SDL 3.4.22 (tag release-3.4.22, commit
# 4efb4a0d95e8187a77f2574d197e6843e483c5bf), checked against its SHA-256. The
# patches are written against this version: moving it means applying them
# again (or dropping one SDL fixed), per the table in sdl.zh-Hant.md.
# FetchContent runs the patch step again only when its command changes, so the
# command carries a digest of the patches: a tree fetched before a patch was
# added or changed gets it on its next configure.
file(GLOB gyo_sdl3_patches CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/patches/*.patch")
list(SORT gyo_sdl3_patches)
set(gyo_sdl3_patch_text "")
foreach(patch IN LISTS gyo_sdl3_patches)
    file(READ "${patch}" text)
    string(APPEND gyo_sdl3_patch_text "${patch}\n${text}")
endforeach()
string(SHA256 gyo_sdl3_patch_digest "${gyo_sdl3_patch_text}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${gyo_sdl3_patches})

FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
    URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
    PATCH_COMMAND "${CMAKE_COMMAND}"
                  -DSOURCE_DIR=<SOURCE_DIR>
                  "-DPATCH_DIR=${CMAKE_CURRENT_LIST_DIR}/patches"
                  "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
                  "-DPATCH_DIGEST=${gyo_sdl3_patch_digest}"
                  -P "${CMAKE_CURRENT_LIST_DIR}/cmake/ApplyPatches.cmake"
)
FetchContent_MakeAvailable(SDL3)

# A source given through FETCHCONTENT_SOURCE_DIR_SDL3 skips the patch step;
# building it unpatched would bring the fixed defects back silently.
file(STRINGS "${sdl3_SOURCE_DIR}/src/video/cocoa/SDL_cocoakeyboard.m" gyo_sdl3_patched
    REGEX "gyo-cocoa-ime-composing-keydown" LIMIT_COUNT 1)
if(NOT gyo_sdl3_patched)
    message(FATAL_ERROR
        "The SDL source at ${sdl3_SOURCE_DIR} lacks GYO's patches; apply "
        "${CMAKE_CURRENT_LIST_DIR}/patches/*.patch to it (docs/architecture/target/v2/sdl.zh-Hant.md, SDL patches).")
endif()

# What the sdl* Plugins share, in GYO's words (no SDL3/ include, no SDL link): the clock pairing and the opaque
# window handle.
add_library(gyo_sdl STATIC src/ClockPair.cpp)
add_library(GYO::SDL ALIAS gyo_sdl)
target_include_directories(gyo_sdl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(gyo_sdl PUBLIC GYO::Time)
target_compile_features(gyo_sdl PUBLIC cxx_std_20)
# SDL's log through Base::Log (include/plugins/sdl/Log.hpp): a library of its own, since GYO::SDL links no SDL, and one
# for all sdl* Plugins, so that a message's repetitions are counted once whichever of them started SDL.
add_library(gyo_sdl_log STATIC src/adapters/sdl/Log.cpp)
add_library(GYO::SDLLog ALIAS gyo_sdl_log)
target_include_directories(gyo_sdl_log PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(gyo_sdl_log PRIVATE GYO::Base SDL3::SDL3-static)
target_compile_features(gyo_sdl_log PUBLIC cxx_std_20)
# The licenses of SDL and of the code it carries inside (hidapi, under the BSD terms of its three choices; yuv2rgb), on
# the library that compiles them (the sdl* Plugins link it; GYO::SDL carries no SDL), for the package notices
# (build/cmake/GyoLicenses.cmake). Listed whether or not a platform compiles them in: a notice too many costs nothing.
gyo_third_party_license(SDL3::SDL3-static NAME "SDL" FILES "${sdl3_SOURCE_DIR}/LICENSE.txt")
gyo_third_party_license(SDL3::SDL3-static NAME "SDL: hidapi" FILES "${sdl3_SOURCE_DIR}/src/hidapi/LICENSE-bsd.txt")
gyo_third_party_license(SDL3::SDL3-static NAME "SDL: yuv2rgb" FILES "${sdl3_SOURCE_DIR}/src/video/yuv2rgb/LICENSE")
foreach(library gyo_sdl gyo_sdl_log)
    if(MSVC)
        target_compile_options(${library} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${library} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
