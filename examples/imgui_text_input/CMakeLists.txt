# Dear ImGui's text fields on a real window and an input method (tools-port declaration, section 6.1: T0's one machine
# check, "Windows real machine presses the input method once"): the candidate window and the composition's place are
# what CI cannot see. Two Worlds as a tool's Product (plugins/imgui's README): the document World with world_imgui and
# sdl_window, the render World with imgui_render and sdl_gpu.
gyo_add_example(gyo_example_imgui_text_input main.cpp GYO::WorldImgui GYO::Imgui GYO::Input GYO::Window GYO::Camera
                GYO::Transform)
gyo_product_units(gyo_example_imgui_text_input MODULES render_world world_render camera_render
                  PLUGINS sdl_window sdl_gpu world_imgui imgui_render)
if(MSVC)
    # The example's literals are UTF-8 (the instructions in the window name the input methods).
    target_compile_options(gyo_example_imgui_text_input PRIVATE /utf-8)
endif()
if(BUILD_TESTING)
    # A shown window on a GPU (label gpu: L1 runs it on Linux on Lavapipe under Xvfb): the first text field is focused
    # by itself, at least one frame is shown, no frame and no window request fails.
    add_test(NAME imgui_text_input.example COMMAND gyo_example_imgui_text_input --frames 120)
    set_tests_properties(imgui_text_input.example PROPERTIES LABELS "gpu" TIMEOUT 120)
    # An SDL assertion ends the run instead of showing SDL's dialog (SDL_ASSERT=abort; render-pipeline declaration 14.9).
    set_property(TEST imgui_text_input.example APPEND PROPERTY ENVIRONMENT "SDL_ASSERT=abort")
endif()
