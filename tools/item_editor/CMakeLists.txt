# The item editor: the editor of the game's item database (object_fps_pvp's items/<i>/item.json records and the table
# items/items.json). The core is headless: the record's fields and their limits, the rules the game checks between
# records, reading and writing the files (a member left alone keeps its text), the steps to undo. The tool keeps its
# own knowledge of the format and links no game (AGENTS.md 1.7); tests/item_editor reads what it writes back with the
# game's reading when the game is in the build. Files go through engine/io, JSON through the json Module.
add_library(gyo_item_editor_core STATIC
    src/FileAccess.cpp
    src/ItemDatabase.cpp
    src/ItemRecord.cpp
)
target_include_directories(gyo_item_editor_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(gyo_item_editor_core PUBLIC cxx_std_20)
target_link_libraries(gyo_item_editor_core
    PUBLIC GYO::Base GYO::Json
    PRIVATE GYO::IO
)
set(_gyo_item_editor_targets gyo_item_editor_core)

foreach(_target IN LISTS _gyo_item_editor_targets)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${_target} PRIVATE NOMINMAX)
    else()
        target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
