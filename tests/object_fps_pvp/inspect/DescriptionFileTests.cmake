# games/object_fps_pvp/editor/description.json is what the game's program writes, byte for byte: the level editor reads
# the committed file, so a kind changed without writing it again would show an author the fields of an older game.
#   -DINSPECT=<gyo_object_fps_pvp-inspect> -DCOMMITTED=<the file in the repository> -DWORK=<a folder to write in>
#   -DBAKE=<the product's bake.json>
cmake_minimum_required(VERSION 3.30)
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(written "${WORK}/description.json")

execute_process(COMMAND "${INSPECT}" describe "${written}" RESULT_VARIABLE result ERROR_VARIABLE error)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "[pvp-describe-writes] describe ended with ${result}: ${error}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${written}" "${COMMITTED}" RESULT_VARIABLE different)
if(NOT different EQUAL 0)
    message(FATAL_ERROR "[pvp-description-current] ${COMMITTED} is not what the game says now. Write it again:\n"
        "  ${INSPECT} describe ${COMMITTED}")
endif()

# How it ends otherwise (tools/editor/docs/game-contract.zh-Hant.md 2): 2 when not asked rightly, 1 when it cannot
# write, which it says. A file stands where the folder would be.
foreach(arguments "" "describe" "describe;${written};more" "tell;${written}")
    execute_process(COMMAND "${INSPECT}" ${arguments} RESULT_VARIABLE result ERROR_VARIABLE error)
    if(NOT result EQUAL 2 OR NOT error MATCHES "usage:")
        message(FATAL_ERROR "[pvp-describe-usage] '${arguments}' ended with ${result}: ${error}")
    endif()
endforeach()
execute_process(COMMAND "${INSPECT}" describe "${written}/description.json" RESULT_VARIABLE result ERROR_VARIABLE error)
if(NOT result EQUAL 1 OR error STREQUAL "")
    message(FATAL_ERROR "[pvp-describe-refused] a file it cannot write ended with ${result}: ${error}")
endif()

# The editor finds the program in bake.json by its role. Of a generator with several configurations the path is one
# configuration's, which need not be the one tested: only the file's name is compared.
file(READ "${BAKE}" bake)
get_filename_component(expected "${INSPECT}" NAME)
foreach(role main inspect)
    string(JSON ${role}_program ERROR_VARIABLE missing GET "${bake}" programs ${role})
    if(missing)
        message(FATAL_ERROR "[pvp-programs] ${BAKE} does not say where the program '${role}' is")
    endif()
endforeach()
get_filename_component(named "${inspect_program}" NAME)
if(NOT named STREQUAL expected)
    message(FATAL_ERROR "[pvp-programs] ${BAKE} names ${inspect_program} for inspect, not ${expected}")
endif()
