# Tests and guards of the Engine kernel
# (docs/architecture/plans/kernel/kernel-scaffold-declaration.zh-Hant.md,
# docs/architecture/plans/kernel/registry-schedule-declaration.zh-Hant.md).
# Nothing here may need an SDL component: the Linux core preset runs it too.

# The kernel test executable links only GYO::Kernel and gyo_test_support
# (GYO::Base and doctest), so a kernel header that needs anything else does not
# compile here. (The G-5 export and its fixture moved to the authority Module,
# tests/common/authority; v8-arch-gyo2-authority-rollback step 6.)
set(GYO_KERNEL_TEST_SOURCES
    TestMain.cpp
    SignatureTests.cpp
    RegistryTests.cpp
    StartupCheckTests.cpp
    SchedulerTests.cpp
    CoverageTests.cpp
    WorldTests.cpp
    ExecutorTests.cpp
    AccessCheckTests.cpp
    InitialValueTests.cpp
    HookFlushTests.cpp
    SpawnRejectTests.cpp
    NestedRunTests.cpp
    RegistrationRoundTests.cpp
    ImmediateChangeTests.cpp
    MessageCursorTests.cpp
    ObserverTests.cpp
    TraceSpanTests.cpp
    HashTests.cpp
    RestoreTests.cpp
    ResourceChangedTests.cpp
    RelationshipTests.cpp
    ExtractTests.cpp
    ConditionValueTests.cpp
    WriteNumberTests.cpp
    ParamPackTests.cpp
    NetResultTests.cpp
)
function(gyo_kernel_test_executable name)
    add_executable(${name} ${ARGN})
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(${name} PRIVATE GYO::Kernel gyo_test_support doctest::doctest)
    # Same warning level as the math and entity store tests, so header code
    # that would warn in a consumer fails here first. doctest includes
    # <windows.h> on MSVC, so its min and max macros are turned off.
    # /bigobj: RelationshipTests.cpp exceeds MSVC's default section limit (C1128).
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /permissive- /bigobj)
        target_compile_definitions(${name} PRIVATE NOMINMAX)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()
gyo_kernel_test_executable(gyo_kernel_tests ${GYO_KERNEL_TEST_SOURCES})

# Spec J-18 "a different link order gives the same ids": the same sources in the
# reverse order. Both executables check the same Registry fingerprint golden.
list(REVERSE GYO_KERNEL_TEST_SOURCES)
gyo_kernel_test_executable(gyo_kernel_tests_reversed ${GYO_KERNEL_TEST_SOURCES})

# DI-KS 14 (v8-arch-gyo2-thread-binding-by-runner): destroying a World whose
# thread-bound resource was put in on another thread fails a GYO_ASSERT. A
# destructor cannot throw to doctest, so the probe is its own process
# (ThreadBoundProbe.cpp: exit 0 when the assertion fired).
add_executable(gyo_kernel_thread_bound_probe ThreadBoundProbe.cpp)
target_link_libraries(gyo_kernel_thread_bound_probe PRIVATE GYO::Kernel)
add_test(NAME kernel.J-6_thread_bound_destroy COMMAND gyo_kernel_thread_bound_probe)
set_tests_properties(kernel.J-6_thread_bound_destroy PROPERTIES LABELS "cpu" TIMEOUT 60
    PASS_REGULAR_EXPRESSION "thread-bound destroy: GYO_ASSERT failed as expected")

# Error levels D1 (docs/architecture/target/v2/error-levels-declaration.zh-Hant.md section 9.2,
# [el-silent-kernel]): the kernel's Err paths leave standard error empty (tests/common/support/SilentProbe.cmake).
gyo_add_silent_probe(kernel.el-silent gyo_kernel_tests "${CMAKE_CURRENT_SOURCE_DIR}/silent_cases.txt")

# One ctest per J entry of the registry-schedule batch (declaration section 2)
# and of the world-exec batch (world-exec declaration judgement 2), so each
# appears by name in the L1 tests.xml. The doctest cases of entry J-n are named
# "J-n: ..." ("J-32:*" does not match "J-32b: ...").
# J-15, J-16, J-38, J-39 and J-41 have no case in the kernel since the writer
# count, the digest set and the zone rules left (v8-arch-gyo2-authority-rollback
# step 2, declaration 9.2); J-17 and J-40 since the G-5 export, Z6 and Z8 moved
# to the authority Module (step 6).
set(GYO_KERNEL_J_ENTRIES
    J-1 J-2 J-3 J-4 J-5 J-6 J-7 J-8
    J-10 J-11 J-12 J-13 J-14 J-18 J-19 J-20 J-21 J-22 J-23 J-24 J-25
    J-26 J-27 J-29 J-30 J-31 J-32 J-32b J-33 J-34 J-35 J-36 J-37
    J-44 J-45 J-47 J-50 J-52 J-53 J-54 J-55 J-56 J-57 J-59)
# A filter that matches no case would pass silently, so a run of zero cases fails.
foreach(entry IN LISTS GYO_KERNEL_J_ENTRIES)
    add_test(NAME kernel.${entry} COMMAND gyo_kernel_tests "--test-case=${entry}:*")
endforeach()
# Everything else in the executable (cases not named by a J entry),
# plus the J-18 link-order run.
add_test(NAME kernel.others COMMAND gyo_kernel_tests "--test-case-exclude=J-*,relationship:*")
# ChildOf and Children (kernel DI-KS 29 to 33; declaration v8-arch-gyo2-kernel-relationship 12.1).
add_test(NAME kernel.relationship COMMAND gyo_kernel_tests "--test-case=relationship:*")
add_test(NAME kernel.J-18_link_order COMMAND gyo_kernel_tests_reversed "--test-case=J-18:*")
foreach(test IN LISTS GYO_KERNEL_J_ENTRIES ITEMS others relationship J-18_link_order)
    set_tests_properties(kernel.${test} PROPERTIES LABELS "cpu" TIMEOUT 60
        FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
endforeach()

# Text guards, run on the repository as text so they give the same result on
# every platform; their self-tests run them on synthetic trees. -B: no
# bytecode is written into the source tree, so an edited guard is never run
# from a stale cache.
#   kernel.guard         spec J-9 (target/kernel DI-KS 3 and 15, target/naming
#                        DI 4, target/error-handling DI 2)
# The naming guard (every Engine unit, not the kernel's) is tests/common/naming.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME kernel.guard
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/kernel_guard.py" --root "${GYO_REPOSITORY_ROOT}")
add_test(NAME kernel.guard_selftest
    COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}" -p "test_kernel_guard.py" -v)
# kernel.store_stamp_guard: engine/entity_store holds no change stamp (target/world section 6; world-exec).
add_test(NAME kernel.store_stamp_guard
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/store_stamp_guard.py" --root "${GYO_REPOSITORY_ROOT}")
add_test(NAME kernel.store_stamp_guard_selftest
    COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}" -p "test_store_stamp_guard.py" -v)
set_tests_properties(kernel.store_stamp_guard kernel.store_stamp_guard_selftest PROPERTIES LABELS "cpu" TIMEOUT 60)
set_tests_properties(kernel.guard kernel.guard_selftest PROPERTIES LABELS "cpu" TIMEOUT 60)

# Writable data symbols of the kernel library (registry-schedule declaration
# section 3 item 1, judgement 9; world-exec makes both allowed names required,
# so the set is exactly the two of spec A.6: world-exec declaration section 3 item 1): what kernel_guard's K4 cannot see (a
# namespace-scope variable without "static"). nm on Linux and macOS; Windows is
# a declared limit (MSVC has no nm; dumpbin's output has another shape).
if(NOT MSVC AND NOT CMAKE_NM)
    message(FATAL_ERROR "kernel.symbols: no nm found (CMAKE_NM); the writable-symbol guard would silently vanish")
endif()
if(NOT MSVC)
    add_test(NAME kernel.symbols
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/kernel_symbols.py"
            --nm "${CMAKE_NM}" --library "$<TARGET_FILE:gyo_kernel>" --require "TypeKey anchor"
            --require tlCurrent)
    set_tests_properties(kernel.symbols PROPERTIES LABELS "cpu" TIMEOUT 60)
endif()
add_test(NAME kernel.symbols_selftest
    COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}" -p "test_kernel_symbols.py" -v)
set_tests_properties(kernel.symbols_selftest PROPERTIES LABELS "cpu" TIMEOUT 60)

# BU-3 record executable (migration plan section 6): finish with 500 synthetic
# Systems. Not a ctest: shared-runner timings are noise; run it by hand in
# Release and keep its output under build/evidence/.
add_executable(gyo_kernel_finish_record FinishRecord.cpp)
target_link_libraries(gyo_kernel_finish_record PRIVATE GYO::Kernel gyo_test_support)
if(MSVC)
    target_compile_options(gyo_kernel_finish_record PRIVATE /bigobj)
endif()

# BU-2 record executable (migration plan section 6; world-exec declaration
# judgement 8): the kernel's own overhead on a synthetic Registry. Not a ctest
# either; run by hand in Release, output under build/evidence/kernel-world-exec/.
add_executable(gyo_kernel_world_exec_record WorldExecRecord.cpp)
target_link_libraries(gyo_kernel_world_exec_record PRIVATE GYO::Kernel)
if(MSVC)
    target_compile_options(gyo_kernel_world_exec_record PRIVATE /bigobj)
endif()

# Compile-failure samples (a) (spec J-10, migration plan U5; after the review
# also J-11, J-13, member functions and hooks): one source, built
# at configure time once per variant. The control must compile, so a failure of
# another variant comes from the sample, not from include paths or flags; each
# rejected variant must fail, and with a static assertion's failure that names
# its own marker on the same line, so a failure for any other reason is not
# counted as expected (AGENTS 14.2; the judgement and why the marker alone is not
# enough: tests/common/support/ExpectStaticAssert.cmake).
# NO_CACHE: the check runs on every configure; the sample and the kernel headers
# are configure dependencies, so editing one re-runs the check. Any mismatch
# stops the configure. CMake folds long FATAL_ERROR messages; mutation
# expectations use the first words only.
include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectStaticAssert.cmake")
# label: the ctest-like name in the messages; sample: the file under compile_fail/;
# the rest: NAME:MARKER pairs, one try_compile per variant (-DGYO_KERNEL_SAMPLE_NAME
# for the System contract sample, -DNAME for the relationship sample: prefix).
function(gyo_kernel_compile_fail_samples label sample prefix)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/${sample}")
    # The include directories GYO::Kernel gives its users (kernel, base and,
    # since world-exec's Delta-3, entity_store).
    set(includes "${GYO_REPOSITORY_ROOT}/engine/ecs/kernel/include;${GYO_REPOSITORY_ROOT}/engine/core/base/include;${GYO_REPOSITORY_ROOT}/engine/ecs/entity_store/include")
    # try_compile does not inherit directory compile options; MSVC needs the
    # standard-conforming preprocessor that engine/base/Assert.hpp requires
    # (build/cmake/GyoBuild.cmake) and the conformance mode the kernel builds with.
    set(flags)
    if(MSVC)
        set(flags /Zc:preprocessor /permissive-)
    endif()
    file(GLOB kernel_headers "${GYO_REPOSITORY_ROOT}/engine/ecs/kernel/include/engine/kernel/*.hpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}" ${kernel_headers})

    string(TIMESTAMP start "%s%f")
    try_compile(accepted SOURCES "${source}"
        CMAKE_FLAGS "-DINCLUDE_DIRECTORIES=${includes}"
        COMPILE_DEFINITIONS -DGYO_KERNEL_SAMPLE_ACCEPTED ${flags}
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
    foreach(variant IN LISTS ARGN)
        string(REPLACE ":" ";" parts "${variant}")
        list(GET parts 0 name)
        list(GET parts 1 marker)
        string(TIMESTAMP before "%s%f")
        try_compile(rejected SOURCES "${source}"
            CMAKE_FLAGS "-DINCLUDE_DIRECTORIES=${includes}"
            COMPILE_DEFINITIONS -D${prefix}${name} ${flags}
            CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON
            OUTPUT_VARIABLE rejected_output
            NO_CACHE)
        string(TIMESTAMP after "%s%f")
        math(EXPR variant_ms "(${after} - ${before}) / 1000")
        if(rejected)
            message(FATAL_ERROR "${label}: variant ${name} compiled; "
                "the kernel no longer rejects it")
        endif()
        gyo_expect_static_assert_failure(${label} ${name} ${marker} "${rejected_output}")
        string(APPEND summary "; ${name} rejected with ${marker} in ${variant_ms} ms")
    endforeach()
    message(STATUS "${label} (try_compile): ${summary}")
endfunction()
gyo_kernel_compile_fail_samples(kernel.compile_fail_sample SystemContractSample.cpp GYO_KERNEL_SAMPLE_
    CAPTURE:GYO_KERNEL_REJECT_CAPTURE WORLD:GYO_KERNEL_REJECT_PARAMETER
    RETURN:GYO_KERNEL_REJECT_RETURN SELF_CONFLICT:GYO_KERNEL_REJECT_SELF_CONFLICT
    CONDITION_WRITE:GYO_KERNEL_REJECT_CONDITION_WRITE
    CONDITION_CAPTURE:GYO_KERNEL_REJECT_CAPTURE CONDITION_VALUE:GYO_KERNEL_REJECT_CONDITION_VALUE
    MEMBER:GYO_KERNEL_REJECT_MEMBER_FUNCTION HOOK_PARAMETER:GYO_KERNEL_REJECT_PARAMETER
    HOOK_MESSAGE_READER:GYO_KERNEL_REJECT_HOOK_MESSAGE_READER
    OBSERVER_EXCLUSIVE_WORLD:GYO_KERNEL_REJECT_OBSERVER_EXCLUSIVE_WORLD
    OBSERVER_ON:GYO_KERNEL_REJECT_OBSERVER_ON
    PROPAGATE_ALONG:GYO_KERNEL_REJECT_EVENT_PROPAGATE_ALONG
    STOP_PROPAGATION:GYO_KERNEL_REJECT_STOP_PROPAGATION
    HANDLE_COPY:GYO_KERNEL_SAMPLE_HANDLE_NOT_COPYABLE
    KERNEL_DIAGNOSTICS:GYO_KERNEL_REJECT_KERNEL_DIAGNOSTICS)
# The relationships (DI-KS 29; declarations v8-arch-gyo2-kernel-relationship 12.2, v8-arch-gyo2-kernel-relationship-general
# 9.1): one variant per refused entry and relationship.
gyo_kernel_compile_fail_samples(kernel.relationship_compile_fail RelationshipSample.cpp ""
    REL_WRITE_TERM_CHILDOF:GYO_KERNEL_REJECT_RELATIONSHIP_WRITE_TERM
    REL_WRITE_TERM_CHILDREN:GYO_KERNEL_REJECT_RELATIONSHIP_WRITE_TERM
    REL_WORLD_GET_MUT_CHILDOF:GYO_KERNEL_REJECT_RELATIONSHIP_WORLD_GET_MUT
    REL_WORLD_GET_MUT_CHILDREN:GYO_KERNEL_REJECT_RELATIONSHIP_WORLD_GET_MUT
    REL_EXCLUSIVE_MODIFY_CHILDOF:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_MODIFY
    REL_EXCLUSIVE_MODIFY_CHILDREN:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_MODIFY
    REL_COMMANDS_INSERT:GYO_KERNEL_REJECT_RELATIONSHIP_COMMANDS_INSERT
    REL_COMMANDS_REMOVE:GYO_KERNEL_REJECT_RELATIONSHIP_COMMANDS_REMOVE
    REL_COMMANDS_FOR_INSERT:GYO_KERNEL_REJECT_RELATIONSHIP_COMMANDS_FOR_INSERT
    REL_COMMANDS_FOR_REMOVE:GYO_KERNEL_REJECT_RELATIONSHIP_COMMANDS_FOR_REMOVE
    REL_SPAWN:GYO_KERNEL_REJECT_RELATIONSHIP_SPAWN
    REL_SPAWN_WITH_ID:GYO_KERNEL_REJECT_RELATIONSHIP_SPAWN_WITH_ID
    REL_EXCLUSIVE_INSERT:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_INSERT
    REL_EXCLUSIVE_REMOVE:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_REMOVE
    REL_EXCLUSIVE_SPAWN:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_SPAWN
    REL_EXCLUSIVE_SPAWN_WITH_ID:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_SPAWN_WITH_ID
    REL_WORLD_INSERT:GYO_KERNEL_REJECT_RELATIONSHIP_WORLD_INSERT
    REL_WORLD_REMOVE:GYO_KERNEL_REJECT_RELATIONSHIP_WORLD_REMOVE
    REL_INITIAL_VALUE:GYO_KERNEL_REJECT_RELATIONSHIP_INITIAL_VALUE
    REL_DIAGNOSTICS:GYO_KERNEL_REJECT_KERNEL_DIAGNOSTICS
    REL_WRITE_TERM_ITEM_IN:GYO_KERNEL_REJECT_RELATIONSHIP_WRITE_TERM
    REL_WRITE_TERM_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_WRITE_TERM
    REL_WORLD_GET_MUT_ITEM_IN:GYO_KERNEL_REJECT_RELATIONSHIP_WORLD_GET_MUT
    REL_WORLD_GET_MUT_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_WORLD_GET_MUT
    REL_EXCLUSIVE_MODIFY_ITEM_IN:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_MODIFY
    REL_EXCLUSIVE_MODIFY_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_MODIFY
    REL_COMMANDS_INSERT_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_COMMANDS_INSERT
    REL_COMMANDS_REMOVE_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_COMMANDS_REMOVE
    REL_COMMANDS_FOR_INSERT_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_COMMANDS_FOR_INSERT
    REL_COMMANDS_FOR_REMOVE_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_COMMANDS_FOR_REMOVE
    REL_SPAWN_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_SPAWN
    REL_SPAWN_WITH_ID_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_SPAWN_WITH_ID
    REL_EXCLUSIVE_INSERT_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_INSERT
    REL_EXCLUSIVE_REMOVE_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_REMOVE
    REL_EXCLUSIVE_SPAWN_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_SPAWN
    REL_EXCLUSIVE_SPAWN_WITH_ID_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_SPAWN_WITH_ID
    REL_WORLD_INSERT_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_WORLD_INSERT
    REL_WORLD_REMOVE_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_WORLD_REMOVE
    REL_INITIAL_VALUE_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_INITIAL_VALUE
    REL_COMPONENT_ITEM_IN:GYO_KERNEL_REJECT_RELATIONSHIP_COMPONENT
    REL_COMPONENT_HELD_ITEMS:GYO_KERNEL_REJECT_RELATIONSHIP_COMPONENT
    REL_INITIAL_VALUE_CHILDOF:GYO_KERNEL_REJECT_RELATIONSHIP_SOURCE_INITIAL_VALUE
    REL_INITIAL_VALUE_ITEM_IN:GYO_KERNEL_REJECT_RELATIONSHIP_SOURCE_INITIAL_VALUE
    REL_NOT_SOURCE_RELATIONSHIP:GYO_KERNEL_REJECT_RELATIONSHIP_DECLARATION
    REL_NOT_SOURCE_TARGET:GYO_KERNEL_REJECT_RELATIONSHIP_DECLARATION)
# The World summary's declaration (DI-KS 27; v8-arch-gyo2-summary-exclude): a type declared out of the summary that
# has a hash function, one variant per registration.
gyo_kernel_compile_fail_samples(kernel.summary_compile_fail SummarySample.cpp ""
    SX_COMPONENT:GYO_KERNEL_REJECT_SUMMARY_EXCLUDED_HASHED
    SX_RESOURCE:GYO_KERNEL_REJECT_SUMMARY_EXCLUDED_HASHED
    SX_MESSAGE:GYO_KERNEL_REJECT_SUMMARY_EXCLUDED_HASHED
    SX_RELATIONSHIP:GYO_KERNEL_REJECT_SUMMARY_EXCLUDED_HASHED)

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Delta-1 of the migration plan: the kernel is a leaf directly above GYO::Base;
# Delta-3 (world-exec) adds GYO::EntityStore, whose algorithms keep the World's
# columns. Its links, private and interface alike, are exactly these two.
# Checked once the whole project is configured, so an edge added later from
# another directory is seen too.
function(gyo_expect_kernel_links)
    gyo_expect_links(gyo_kernel GYO::Base GYO::EntityStore)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_kernel_links)

# The skeleton end to end, written without any zone, role or rollback
# (SkeletonTests.cpp): behaviour cases, and limit cases that only print timings
# (read them in the test output; they assert correctness, not time).
gyo_kernel_test_executable(gyo_kernel_skeleton_tests TestMain.cpp SkeletonTests.cpp)
add_test(NAME kernel.skeleton COMMAND gyo_kernel_skeleton_tests "--test-case=skeleton:*")
add_test(NAME kernel.skeleton_limits COMMAND gyo_kernel_skeleton_tests "--test-case=limits:*")
set_tests_properties(kernel.skeleton kernel.skeleton_limits PROPERTIES LABELS "cpu" TIMEOUT 300)
