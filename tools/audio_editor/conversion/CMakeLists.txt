# A source WAV as a clip the audio Module plays, alone: what a tool that brings sounds in links, without the window,
# the player and the project files. Such a tool adds this directory itself, as the builds that leave the audio editor
# out have no other way to it; whoever comes second finds it there.
if(TARGET gyo_audio_editor_conversion)
    return()
endif()
add_library(gyo_audio_editor_conversion STATIC ../src/Conversion.cpp ../src/Edit.cpp ../src/Wav.cpp)
target_include_directories(gyo_audio_editor_conversion PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_compile_features(gyo_audio_editor_conversion PUBLIC cxx_std_20)
target_link_libraries(gyo_audio_editor_conversion PUBLIC GYO::Base GYO::Audio)
# Reproducible conversion: no fused multiply-add, so a compiler may not round the filter differently from the plain
# expression (the same source and settings give the same bytes on every platform).
if(NOT MSVC)
    set_source_files_properties(../src/Conversion.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()
