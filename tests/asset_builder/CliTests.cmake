# The command line's success and failure paths and exit codes, run with cmake -P. Inputs: BUILDER (the executable),
# WORK (a scratch folder).
get_filename_component(WORK "${WORK}" ABSOLUTE)
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/working")
set(content "${WORK}/content")
file(CONFIGURE OUTPUT "${content}/content.json" CONTENT "{\n  \"version\": 1,\n  \"catalogs\": [\"asset_catalog.json\"]\n}\n" @ONLY NEWLINE_STYLE LF)
file(CONFIGURE OUTPUT "${content}/asset_catalog.json" CONTENT "{\n  \"version\": 1,\n  \"assets\": []\n}\n" @ONLY NEWLINE_STYLE LF)
file(CONFIGURE OUTPUT "${content}/asset_build.json" CONTENT [=[{
  "schema": "gyo.asset_build",
  "version": 1,
  "builds": [
    {
      "source": "e.model_events.json",
      "outputs": {
        "anim_events": { "id": "game.anim_events.e", "path": "e.anim_events.json", "format": "gyo.anim_events", "version": 2 },
        "event_sounds": { "id": "game.event_sounds.e", "path": "e.event_sounds.json", "format": "gyo.event_sounds", "version": 2 }
      },
      "params": { "sound_settings": "sfx.json" }
    }
  ]
}
]=] @ONLY NEWLINE_STYLE LF)
file(CONFIGURE OUTPUT "${content}/e.model_events.json" CONTENT "{\"schema\": \"gyo.model_events\", \"version\": 1, \"clips\": [], \"sounds\": {}}\n" @ONLY NEWLINE_STYLE LF)
file(CONFIGURE OUTPUT "${content}/sfx.json" CONTENT "{\"groups\": {\"effects\": 1.0}}\n" @ONLY NEWLINE_STYLE LF)
file(CONFIGURE OUTPUT "${WORK}/notes.txt" CONTENT "notes\n" @ONLY NEWLINE_STYLE LF)

set(last_output "")
macro(check expected name)
    execute_process(COMMAND "${BUILDER}" ${ARGN} WORKING_DIRECTORY "${WORK}/working"
        RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 60)
    if(NOT code STREQUAL "${expected}")
        message(FATAL_ERROR "${name}: exit ${code}, expected ${expected}\n${out}${err}")
    endif()
    set(last_output "${out}${err}")
endmacro()
macro(expect_output name pattern)
    if(NOT last_output MATCHES "${pattern}")
        message(FATAL_ERROR "${name}: the output does not match '${pattern}'\n${last_output}")
    endif()
endmacro()
macro(expect_file name path pattern)
    file(READ "${path}" text)
    if(NOT text MATCHES "${pattern}")
        message(FATAL_ERROR "${name}: ${path} does not match '${pattern}'\n${text}")
    endif()
endmacro()

check(0 help --help)
expect_output(help "gyo_asset_builder build --content")
check(2 no_command)
check(2 unknown_command bake-all --content "${content}")
check(2 build_without_content build)
check(2 build_unknown_option build --content "${content}" --all)
check(2 import_missing_option import --content "${content}" --file "${WORK}/notes.txt" --path notes.txt --id game.text.notes)

# check before a build: what is missing, refused (4).
check(4 check_stale check --content "${content}")
expect_output(check_stale "missing e[.]anim_events[.]json")
check(0 build build --content "${content}")
expect_output(build "registered game[.]event_sounds[.]e")
expect_file(build "${content}/asset_catalog.json" "\"id\": \"game[.]anim_events[.]e\", \"type\": \"text\", \"path\": \"e[.]anim_events[.]json\"")
check(0 check_clean check --content "${content}")
expect_output(check_clean "up to date")
check(0 build_source build --content "${content}" --source e.model_events.json)
expect_output(build_source "unchanged e[.]anim_events[.]json")
check(4 build_unknown_source build --content "${content}" --source x.json)

# An output changed by hand: check names it.
file(WRITE "${content}/e.event_sounds.json" "{}\n")
check(4 check_changed check --content "${content}")
expect_output(check_changed "differs e[.]event_sounds[.]json")
check(0 build_again build --content "${content}")

check(0 import import --content "${content}" --file "${WORK}/notes.txt" --path docs/notes.txt --id game.text.notes --type text)
expect_output(import "added game[.]text[.]notes in asset_catalog[.]json")
check(4 import_taken import --content "${content}" --file "${WORK}/notes.txt" --path docs/notes.txt --id game.text.other --type text)
check(3 import_missing_file import --content "${content}" --file "${WORK}/none.txt" --path docs/none.txt --id game.text.none --type text)
check(3 build_missing_root build --content "${WORK}/nothing")

# bake: the build is cmake -E, which copies a report into place (0) or fails (5); no bake.json, or two products
# and none named, is 3.
set(bake "${WORK}/bake-build")
file(WRITE "${WORK}/bake-report.json" [=[{"version": 1, "product": "sample", "succeeded": true, "entries": [
  {"path": "a.txt", "ids": ["sample.a"], "result": "copied", "processor": null}], "failure": null}
]=])
file(WRITE "${bake}/content/sample/bake.json"
    "{\"version\": 1, \"product\": \"sample\", \"command\": [\"${CMAKE_COMMAND}\", \"-E\", \"copy\", \"${WORK}/bake-report.json\", \"${bake}/content/sample/report.json\"], \"report\": \"${bake}/content/sample/report.json\"}\n")
check(0 bake bake "${bake}" --product sample)
expect_output(bake "copied    1 file without a processor")
check(3 bake_unconfigured bake "${bake}" --product other)
check(0 bake_one_product bake "${bake}")
file(WRITE "${bake}/content/other/bake.json" "{\"version\": 1, \"command\": [\"${CMAKE_COMMAND}\"]}\n")
check(3 bake_two_products bake "${bake}")
expect_output(bake_two_products "products: other, sample")
file(WRITE "${bake}/content/sample/bake.json"
    "{\"version\": 1, \"product\": \"sample\", \"command\": [\"${CMAKE_COMMAND}\", \"-E\", \"false\"], \"report\": \"${bake}/content/sample/report.json\"}\n")
check(5 bake_failed bake "${bake}" --product sample)
expect_output(bake_failed "BakeFailed")
