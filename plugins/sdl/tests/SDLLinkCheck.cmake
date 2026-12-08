# Design Invariant SDL-1 of docs/architecture/target/v2/sdl.zh-Hant.md on the configured target graph: only targets of
# the sdl* Plugins link SDL, and always PRIVATE, so no other target gets SDL through them. The sdl* Plugins are the
# rows of the unit register (config/plugins.csv, loaded as GYO_UNITS) named sdl or sdl_<...>; the list is not
# written here, so a Plugin added or removed there changes it. Every target and directory under the roots of
# build/cmake/GyoSourceRoots.txt is checked; a target whose source directory lies under none of them (SDL's own,
# fetched into the build tree) is not ours and is left alone.
#   outside  a target outside plugins/<dir>/ of every sdl* Plugin links SDL;
#   public   a target links SDL PUBLIC or INTERFACE: SDL is in its INTERFACE_LINK_LIBRARIES not wrapped in
#            $<LINK_ONLY:...> (a static or object library's PRIVATE link is recorded there wrapped in it);
#   library  the sdl row's own library (GYO::SDL, what the sdl* Plugins share in GYO's words) links SDL at all.
# SDL is SDL3's targets and its satellite libraries' (SDL3::..., SDL3-static, SDL3-shared, SDL3_<name>::...), as the
# source guard counts SDL3_<name>/ headers as SDL's. A walk that meets no target under engine/ is an error: the
# roots or GYO_REPOSITORY_ROOT are not the repository, and every target would be left alone.
# It names the sdl Plugins, so it lives with them and goes when they are removed (SDL-2), as there is then no SDL to
# link. A module, like tests/common/os/OsDefinitionCheck.cmake, so sdl.link_check runs it on synthetic projects;
# plugins/sdl/tests defers gyo_expect_sdl_links to the end of the configure, so a link added later is seen too.
include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/../../../build/cmake/GyoSourceRoots.cmake")

function(_gyo_sdl_plugin_directories output)
    get_property(loaded GLOBAL PROPERTY GYO_UNITS_ORDER SET)
    if(NOT loaded)
        message(FATAL_ERROR "SDL link check: the unit register (GYO_UNITS) is not loaded; it names the sdl* Plugins")
    endif()
    get_property(order GLOBAL PROPERTY GYO_UNITS_ORDER)
    set(directories "")
    foreach(name IN LISTS order)
        get_property(kind GLOBAL PROPERTY GYO_UNITS_${name}_KIND)
        if(kind STREQUAL "Plugin" AND name MATCHES "^sdl(_[a-z0-9_]+)?$")
            get_property(directory GLOBAL PROPERTY GYO_UNITS_${name}_DIR)
            list(APPEND directories "plugins/${directory}")
        endif()
    endforeach()
    set(${output} "${directories}" PARENT_SCOPE)
endfunction()

# The target of the register's sdl row (GYO::SDL resolved to the target it aliases); empty without that row or
# target (the sdl* Plugins removed or not selected).
function(_gyo_sdl_library output)
    set(library "")
    get_property(order GLOBAL PROPERTY GYO_UNITS_ORDER)
    if("sdl" IN_LIST order)
        get_property(name GLOBAL PROPERTY GYO_UNITS_sdl_TARGET)
        if(TARGET "${name}")
            get_target_property(aliased "${name}" ALIASED_TARGET)
            set(library "${name}")
            if(aliased)
                set(library "${aliased}")
            endif()
        endif()
    endif()
    set(${output} "${library}" PARENT_SCOPE)
endfunction()

function(_gyo_sdl_under relative prefixes output)
    set(under FALSE)
    foreach(prefix IN LISTS prefixes)
        if(relative STREQUAL prefix OR relative MATCHES "^${prefix}/")
            set(under TRUE)
        endif()
    endforeach()
    set(${output} ${under} PARENT_SCOPE)
endfunction()

function(_gyo_sdl_check_target target)
    get_target_property(source_dir ${target} SOURCE_DIR)
    file(RELATIVE_PATH relative "${GYO_REPOSITORY_ROOT}" "${source_dir}")
    _gyo_sdl_under("${relative}" "${GYO_SDL_LINK_ROOTS}" ours)
    if(NOT ours)
        return()
    endif()
    if(relative MATCHES "^engine/")
        set_property(GLOBAL PROPERTY GYO_SDL_LINK_SAW_ENGINE TRUE)
    endif()
    get_target_property(own ${target} LINK_LIBRARIES)
    get_target_property(interface ${target} INTERFACE_LINK_LIBRARIES)
    set(links_sdl FALSE)
    foreach(entry IN LISTS own interface)
        if(entry MATCHES "${GYO_SDL_LINK_PATTERN}")
            set(links_sdl TRUE)
            set(first "${entry}")
            break()
        endif()
    endforeach()
    if(NOT links_sdl)
        return()
    endif()
    if(target STREQUAL GYO_SDL_LIBRARY)
        set_property(GLOBAL APPEND PROPERTY GYO_SDL_LINK_PROBLEMS
            "${target} (${relative}) links ${first}, but the sdl library carries no SDL (only its Plugins link it)")
    endif()
    _gyo_sdl_under("${relative}" "${GYO_SDL_PLUGIN_DIRECTORIES}" in_plugin)
    if(NOT in_plugin)
        list(JOIN GYO_SDL_PLUGIN_DIRECTORIES ", " plugins)
        set_property(GLOBAL APPEND PROPERTY GYO_SDL_LINK_PROBLEMS
            "${target} (${relative}) links ${first} outside the sdl* Plugins (${plugins})")
    endif()
    foreach(entry IN LISTS interface)
        if(entry MATCHES "${GYO_SDL_LINK_PATTERN}" AND NOT entry MATCHES "^\\$<LINK_ONLY:.+>$")
            set_property(GLOBAL APPEND PROPERTY GYO_SDL_LINK_PROBLEMS
                "${target} (${relative}) links ${entry} PUBLIC or INTERFACE (SDL is linked PRIVATE)")
        endif()
    endforeach()
endfunction()

function(_gyo_sdl_walk directory)
    # A standalone tool wrapper adds the repository, which reuses the tool's source directory: follow each directory
    # once along the current ancestry, as the OS definition walk does.
    set(ancestors ${ARGN})
    if(directory IN_LIST ancestors)
        return()
    endif()
    list(APPEND ancestors "${directory}")
    get_property(targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(target IN LISTS targets)
        _gyo_sdl_check_target(${target})
    endforeach()
    get_property(children DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
    foreach(child IN LISTS children)
        _gyo_sdl_walk("${child}" ${ancestors})
    endforeach()
endfunction()

function(gyo_expect_sdl_links)
    # Set here, not at file scope: the deferred call runs in the top directory's scope, and the helpers above see
    # their caller's variables.
    gyo_source_roots(GYO_SDL_LINK_ROOTS)
    # SDL's targets as a link names them, alone or inside a generator expression.
    set(GYO_SDL_LINK_PATTERN "(^|[^A-Za-z0-9_])(SDL3::|SDL3-static|SDL3-shared|SDL3_[A-Za-z0-9_]+::)")
    _gyo_sdl_plugin_directories(GYO_SDL_PLUGIN_DIRECTORIES)
    _gyo_sdl_library(GYO_SDL_LIBRARY)
    set_property(GLOBAL PROPERTY GYO_SDL_LINK_PROBLEMS "")
    set_property(GLOBAL PROPERTY GYO_SDL_LINK_SAW_ENGINE FALSE)
    _gyo_sdl_walk("${CMAKE_SOURCE_DIR}")
    get_property(saw_engine GLOBAL PROPERTY GYO_SDL_LINK_SAW_ENGINE)
    if(NOT saw_engine)
        message(FATAL_ERROR "SDL link check: no target under engine/ of ${GYO_REPOSITORY_ROOT} was seen; "
                            "is GYO_REPOSITORY_ROOT the repository?")
    endif()
    get_property(problems GLOBAL PROPERTY GYO_SDL_LINK_PROBLEMS)
    if(problems)
        list(JOIN problems "\n  " text)
        message(FATAL_ERROR "SDL link check (Design Invariant SDL-1, docs/architecture/target/v2/sdl.zh-Hant.md):\n"
                            "  ${text}")
    endif()
endfunction()
