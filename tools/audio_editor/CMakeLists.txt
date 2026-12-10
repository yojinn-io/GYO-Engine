# The audio editor's command line: info reads a WAV; convert renders it as a clip the audio Module plays (48000 Hz
# PCM16) into a content root and registers it as a "sound" in a catalog asset reads. The clip format and the sound
# loader are the audio Module's (GYO::Audio), the catalog's format and rules asset's (GYO::Asset); where an entry goes
# and the editing of the catalog text are the editor's. Files go through engine/io, JSON through the json Module.
add_library(gyo_audio_editor_core STATIC
    src/Conversion.cpp
    src/Edit.cpp
    src/Editor.cpp
    src/FileAccess.cpp
    src/PreviewPlayer.cpp
    src/ProjectFile.cpp
    src/Registration.cpp
    src/SoundExport.cpp
    src/Wav.cpp
    src/Waveform.cpp
)
target_include_directories(gyo_audio_editor_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(gyo_audio_editor_core PUBLIC cxx_std_20)
target_link_libraries(gyo_audio_editor_core
    PUBLIC GYO::Base GYO::Asset GYO::Audio GYO::Time GYO::Window
    PRIVATE GYO::IO GYO::OS GYO::Json
)
# Reproducible conversion: no fused multiply-add, so a compiler may not round the filter differently from the plain
# expression (the same source and id give the same bytes on every platform).
if(NOT MSVC)
    set_source_files_properties(src/Conversion.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()

add_executable(gyo_audio_editor src/Main.cpp)
target_compile_features(gyo_audio_editor PRIVATE cxx_std_20)
# The UTF-8 command line and console come from the OS layer.
target_link_libraries(gyo_audio_editor PRIVATE gyo_audio_editor_core GYO::OS)
gyo_tool_install_target(TARGET gyo_audio_editor ROLE main)

foreach(_target IN ITEMS gyo_audio_editor_core gyo_audio_editor)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${_target} PRIVATE NOMINMAX)
    else()
        target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
