# The compile-failure sample, run as a test: a CTest test configures this project (gyo_compile_fail_sample,
# ../CompileFailSample.cmake), and the configure is the check. Built at test time, not at the build's configure, so a
# header edit is checked again by the next test run without re-running the build's configure on every edit
# (v8-arch-gyo2-harness-mutation-cost 4.3). try_compile is not scriptable (cmake -P), hence a project.
#
# Inputs (-D, lists joined by "|" so they survive add_test): GYO_SAMPLE_LABEL, GYO_SAMPLE_SOURCE, GYO_SAMPLE_INCLUDES,
# GYO_SAMPLE_CONTROL (the definition of the control), GYO_SAMPLE_PREFIX (prepended to each variant's name),
# GYO_SAMPLE_VARIANTS (NAME:MARKER pairs), GYO_SAMPLE_REASON (what a variant that compiles means).
# The control must compile, so a failure of another variant comes from the sample, not from include paths or flags;
# each variant must fail with a static assertion's failure that names its own marker on the same line
# (ExpectStaticAssert.cmake, the one judgement). Any mismatch stops the configure, which fails the test.
cmake_minimum_required(VERSION 3.25)
project(gyo_compile_fail_sample LANGUAGES CXX)
include("${CMAKE_CURRENT_LIST_DIR}/../ExpectStaticAssert.cmake")

# A sample without variants would check the control alone and pass, so every input but the prefix must be non-empty.
foreach(input IN ITEMS LABEL SOURCE CONTROL REASON VARIANTS)
    if("${GYO_SAMPLE_${input}}" STREQUAL "")
        message(FATAL_ERROR "compile-failure sample: GYO_SAMPLE_${input} is not set")
    endif()
endforeach()
set(label "${GYO_SAMPLE_LABEL}")
string(REPLACE "|" ";" includes "${GYO_SAMPLE_INCLUDES}")
string(REPLACE "|" ";" variants "${GYO_SAMPLE_VARIANTS}")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
# try_compile does not take the directory's compile options; MSVC needs the standard-conforming preprocessor that
# engine/base/Assert.hpp requires (build/cmake/GyoBuild.cmake) and the conformance mode the Engine builds with.
set(flags)
if(MSVC)
    set(flags /Zc:preprocessor /permissive-)
endif()

string(TIMESTAMP start "%s%f")
try_compile(accepted SOURCES "${GYO_SAMPLE_SOURCE}"
    CMAKE_FLAGS "-DINCLUDE_DIRECTORIES=${includes}"
    COMPILE_DEFINITIONS -D${GYO_SAMPLE_CONTROL} ${flags}
    CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON
    OUTPUT_VARIABLE accepted_output
    NO_CACHE)
string(TIMESTAMP after_control "%s%f")
math(EXPR control_ms "(${after_control} - ${start}) / 1000")
if(NOT accepted)
    message(FATAL_ERROR "${label}: the control did not compile, so a sample "
        "cannot tell its own failure from a broken setup:\n${accepted_output}")
endif()
set(summary "control compiled in ${control_ms} ms")
foreach(variant IN LISTS variants)
    string(REPLACE ":" ";" parts "${variant}")
    list(GET parts 0 name)
    list(GET parts 1 marker)
    string(TIMESTAMP before "%s%f")
    try_compile(rejected SOURCES "${GYO_SAMPLE_SOURCE}"
        CMAKE_FLAGS "-DINCLUDE_DIRECTORIES=${includes}"
        COMPILE_DEFINITIONS -D${GYO_SAMPLE_PREFIX}${name} ${flags}
        CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON
        OUTPUT_VARIABLE rejected_output
        NO_CACHE)
    string(TIMESTAMP after "%s%f")
    math(EXPR variant_ms "(${after} - ${before}) / 1000")
    if(rejected)
        message(FATAL_ERROR "${label}: variant ${name} compiled; ${GYO_SAMPLE_REASON}")
    endif()
    gyo_expect_static_assert_failure(${label} ${name} ${marker} "${rejected_output}")
    string(APPEND summary "; ${name} rejected with ${marker} in ${variant_ms} ms")
endforeach()
list(LENGTH variants count)
message(STATUS "${label} (try_compile, ${count} variants, CMAKE_CXX_EXTENSIONS=${CMAKE_CXX_EXTENSIONS}): ${summary}")
