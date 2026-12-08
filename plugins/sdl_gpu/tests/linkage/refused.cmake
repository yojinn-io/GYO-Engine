# sdl_gpu.linkage_refuses_* (v8-arch-gyo2-d3d12-pipeline T1b): the shader tool refuses a fragment stage whose declared
# input is not a 32-bit scalar or vector: it exits non-zero, names the input, and writes no output.
#   cmake -DTOOL=<tool> -DSOURCE=<file.frag.hlsl> -DINCLUDE=<dir> -DOUTPUT=<file.cpp> -DWORK=<dir> -DEXPECT=<regex> -P refused.cmake
file(REMOVE "${OUTPUT}")
get_filename_component(name "${SOURCE}" NAME_WE)
execute_process(
    COMMAND "${TOOL}" --output "${OUTPUT}" --include "${INCLUDE}" --formats dxil --work "${WORK}"
            --shader "${name}.frag" fragment "${SOURCE}"
    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
message("${out}${err}")
if(result EQUAL 0)
    message(FATAL_ERROR "[linkage-refused] ${name}: the tool exited 0")
endif()
if(EXISTS "${OUTPUT}")
    message(FATAL_ERROR "[linkage-refused] ${name}: the tool wrote ${OUTPUT}")
endif()
if(NOT "${out}${err}" MATCHES "${EXPECT}")
    message(FATAL_ERROR "[linkage-refused] ${name}: no message matching ${EXPECT}")
endif()
message("[linkage-refused] ${name}: refused")
