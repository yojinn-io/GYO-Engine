# The units of tool_shell's Product (include/plugins/tool_shell/ToolProduct.hpp), for a tool's executable or test:
# gyo_tool_product_units(<target> [MODULES ...] [PLUGINS ...]) is gyo_product_units with the units DescribeToolProduct
# names added, so a unit the shell adds reaches every tool. The rest (the tool's documentUnits and renderUnits, and the
# backend's sdl_window, sdl_gpu) the tool names. The Modules carried by default (entity_ids, world_time, transform,
# camera, input, window, window_camera) are not named.
function(gyo_tool_product_units target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "MODULES;PLUGINS")
    if(DEFINED ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "gyo_tool_product_units: unknown arguments '${ARG_UNPARSED_ARGUMENTS}' (MODULES, PLUGINS)")
    endif()
    gyo_product_units(${target}
        MODULES render_world world_render camera_render ${ARG_MODULES}
        PLUGINS world_imgui imgui_render tool_shell ${ARG_PLUGINS})
endfunction()
