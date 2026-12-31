# gyo_object_fps_pvp-inspect nav-settings, as the level editor and an author run it: how it ends, and what it writes. What
# the settings say is the world tests' (world: navigation: *, world: check: *).
#   -DINSPECT=<gyo_object_fps_pvp-inspect> -DCONTENT=<the game's content> -DWORK=<a folder to write in>
cmake_minimum_required(VERSION 3.30)
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

# run(<how it ends> <the answer's one member> <what is tried> <content> <arena>): asked both ways, for the editor's answer
# and for the settings file, which is written only when there are settings.
function(run ends member what content arena)
    file(REMOVE "${WORK}/answer.json" "${WORK}/written.nav.json")
    execute_process(COMMAND "${INSPECT}" nav-settings "${content}" "${arena}" "${WORK}/answer.json" RESULT_VARIABLE answered ERROR_VARIABLE error)
    execute_process(COMMAND "${INSPECT}" nav-settings "${content}" "${arena}" --write "${WORK}/written.nav.json" RESULT_VARIABLE wrote ERROR_VARIABLE why)
    if(NOT answered EQUAL ends OR NOT wrote EQUAL ends)
        message(FATAL_ERROR "[nr-command-ends] ${what}: ended with ${answered} and ${wrote}, not ${ends}: ${error}${why}")
    endif()
    if(NOT member STREQUAL "settings" AND (error STREQUAL "" OR why STREQUAL ""))
        message(FATAL_ERROR "[nr-command-ends] ${what}: it does not say why")
    endif()
    if((member STREQUAL "settings" AND NOT EXISTS "${WORK}/written.nav.json") OR (NOT member STREQUAL "settings" AND EXISTS "${WORK}/written.nav.json"))
        message(FATAL_ERROR "[nr-command-writes] ${what}: settings are written when there are some, and only then")
    endif()
    set(first "")
    if(EXISTS "${WORK}/answer.json")
        file(READ "${WORK}/answer.json" said)
        string(JSON first MEMBER "${said}" 0)
    endif()
    if(NOT first STREQUAL member)
        message(FATAL_ERROR "[nr-command-answer] ${what}: answered '${first}', not '${member}'")
    endif()
endfunction()

run(0 "settings" "a map with a scene" "${CONTENT}" "maps/pvp_arena.json")
file(SHA256 "${WORK}/written.nav.json" written)
file(SHA256 "${CONTENT}/maps-src/pvp_arena.nav.json" shipped)
if(NOT written STREQUAL shipped)
    message(FATAL_ERROR "[nr-command-writes] what is written is not the file that ships")
endif()
run(0 "not_needed" "a map without a scene" "${CONTENT}" "maps/biome.json")
run(2 "" "an arena that is not listed" "${CONTENT}" "maps/none.json")

# Content of the test's own, without the table of bodies (nor what this command does not read, the terrains above all).
set(own "${WORK}/content")
file(COPY "${CONTENT}/" DESTINATION "${own}" REGEX "/(maps-src|ui|textures|LICENSES)$|/maps/[^/.]+$|[.](ogg|wav|png)$" EXCLUDE)
run(1 "refused" "no table of bodies" "${own}" "maps/pvp_arena.json")
file(WRITE "${own}/scenes/pvp_arena.json" "{}")
run(1 "problems" "a scene that does not read" "${own}" "maps/pvp_arena.json")

foreach(arguments "nav-settings" "nav-settings;${CONTENT};maps/pvp_arena.json" "nav-settings;${CONTENT};maps/pvp_arena.json;--write")
    execute_process(COMMAND "${INSPECT}" ${arguments} RESULT_VARIABLE result ERROR_VARIABLE error)
    if(NOT result EQUAL 2 OR error STREQUAL "")
        message(FATAL_ERROR "[nr-command-ends] '${arguments}' ended with ${result}: ${error}")
    endif()
endforeach()
