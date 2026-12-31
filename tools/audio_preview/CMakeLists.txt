# Plays one sound at a time at a person's hand, for the tools that let someone listen (the audio editor, the content
# editor). Not a tool by itself: a tool that uses it adds this directory itself, as the builds that leave the other out
# have no other way to it; whoever comes second finds it there.
if(TARGET gyo_audio_preview)
    return()
endif()
add_library(gyo_audio_preview STATIC src/PreviewPlayer.cpp)
target_include_directories(gyo_audio_preview PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(gyo_audio_preview PUBLIC cxx_std_20)
target_link_libraries(gyo_audio_preview PUBLIC GYO::Audio GYO::Time)
# From a windowed tool's Product to its window. Whichever variant comes first declares it; built where one links it.
add_library(gyo_audio_preview_port STATIC EXCLUDE_FROM_ALL src/PreviewPort.cpp)
target_link_libraries(gyo_audio_preview_port PUBLIC gyo_audio_preview GYO::Orchestration PRIVATE GYO::Base)
foreach(_target gyo_audio_preview gyo_audio_preview_port)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${_target} PRIVATE NOMINMAX)
    else()
        target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
