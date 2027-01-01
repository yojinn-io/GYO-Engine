# A clip's clock, its poses and when its sounds start, alone: what a tool that shows clips links, without the window and
# the document. Such a tool adds this directory itself, as the builds that leave the model viewer out have no other way
# to it; whoever comes second finds it there.
if(TARGET gyo_model_viewer_playback)
    return()
endif()
add_library(gyo_model_viewer_playback STATIC ../src/Playback.cpp ../src/Sounds.cpp)
target_include_directories(gyo_model_viewer_playback PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_compile_features(gyo_model_viewer_playback PUBLIC cxx_std_20)
target_link_libraries(gyo_model_viewer_playback PUBLIC GYO::Base GYO::Model GYO::Audio GYO::Time)
