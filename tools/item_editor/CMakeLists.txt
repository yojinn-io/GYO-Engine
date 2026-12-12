# The item editor: the editor of an item database, its own document gyo.item_db (the records of what each item is, its
# text, look and numbers). It reads and writes nothing a game reads and no catalog: turning the document into a game's
# data is AssetBuilder's. The core is headless: the document's format, its records edited a step at a time with undo,
# the paths it names, saving. Files go through engine/io, paths through the OS layer, JSON through the json Module.
add_library(gyo_item_editor_core STATIC
    src/FileAccess.cpp
    src/ItemDatabase.cpp
    src/ItemDocument.cpp
    src/ItemRecord.cpp
    src/References.cpp
)
target_include_directories(gyo_item_editor_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(gyo_item_editor_core PUBLIC cxx_std_20)
target_link_libraries(gyo_item_editor_core
    PUBLIC GYO::Base GYO::Json GYO::IO
    PRIVATE GYO::OS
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
