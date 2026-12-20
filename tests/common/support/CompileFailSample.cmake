# gyo_compile_fail_sample(<label> SOURCE <file> CONTROL <definition> [PREFIX <prefix>] REASON <text>
#                         INCLUDES <dir>... VARIANTS <NAME:MARKER>...)
# A CTest test named <label> (label cpu) that builds a compile-failure sample: the control (defining <definition>)
# must compile, and each variant (defining <prefix><NAME>) must fail with a static assertion's failure naming its
# MARKER. The check is the configure of tests/common/support/compile_fail at test time, so editing a header the
# sample includes needs no configure of this build to be checked again (v8-arch-gyo2-harness-mutation-cost 4.3).
# Each directory includes it itself, as with ExpectStaticAssert.cmake.
include_guard(GLOBAL)

function(gyo_compile_fail_sample label)
    cmake_parse_arguments(PARSE_ARGV 1 sample "" "SOURCE;CONTROL;PREFIX;REASON" "INCLUDES;VARIANTS")
    foreach(required IN ITEMS SOURCE CONTROL REASON VARIANTS)
        if(NOT sample_${required})
            message(FATAL_ERROR "gyo_compile_fail_sample(${label}): ${required} is missing")
        endif()
    endforeach()
    # "|" joins the lists: add_test would split a ";" list into separate arguments.
    string(REPLACE ";" "|" includes "${sample_INCLUDES}")
    string(REPLACE ";" "|" variants "${sample_VARIANTS}")
    # The sample is compiled as this build compiles: the same compiler, generator, platform, flags and language mode
    # (CMAKE_CXX_EXTENSIONS: try_compile takes it from the project that calls it, CMP0067, so without it the sample
    # would build in the compiler's GNU dialect, not the strict one the Engine builds in). A defined variable goes as
    # it is, empty too, so the sample's own build directory never keeps a value this build no longer has.
    set(forwarded)
    foreach(variable IN ITEMS CMAKE_CXX_COMPILER CMAKE_MAKE_PROGRAM CMAKE_CXX_FLAGS CMAKE_CXX_EXTENSIONS
                              CMAKE_OSX_SYSROOT CMAKE_OSX_ARCHITECTURES CMAKE_OSX_DEPLOYMENT_TARGET)
        if(DEFINED ${variable})
            list(APPEND forwarded "-D${variable}=${${variable}}")
        endif()
    endforeach()
    add_test(NAME ${label}
        COMMAND "${CMAKE_COMMAND}" -S "${GYO_REPOSITORY_ROOT}/tests/common/support/compile_fail"
            -B "${CMAKE_CURRENT_BINARY_DIR}/compile_fail/${label}" -G "${CMAKE_GENERATOR}" ${forwarded}
            "-DGYO_SAMPLE_LABEL=${label}" "-DGYO_SAMPLE_SOURCE=${sample_SOURCE}" "-DGYO_SAMPLE_CONTROL=${sample_CONTROL}"
            "-DGYO_SAMPLE_PREFIX=${sample_PREFIX}" "-DGYO_SAMPLE_REASON=${sample_REASON}"
            "-DGYO_SAMPLE_INCLUDES=${includes}" "-DGYO_SAMPLE_VARIANTS=${variants}")
    set_tests_properties(${label} PROPERTIES LABELS cpu)
endfunction()
