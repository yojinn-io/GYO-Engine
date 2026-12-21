# Tests of the net Module, step 1a (docs/architecture/target/v2/net-module-declaration.zh-Hant.md, section 8;
# Design Invariants draft in docs/architecture/target/v2/net.zh-Hant.md). "transport:" is judgement G-2 as
# declared; "header:", "connection:" and "link:" are the unit cases of the header, the Connection and the Links
# ("link:" also runs G-7 over UDP loopback); "handshake:" is G-3, "liveness:" G-4 (step 1b); "module:" is G-1
# and the net Module in a Product with a MemoryLink. "channelkind:" and "channel:" are C1 and C2-C12 of the net
# channels declaration (docs/architecture/target/v2/net-channels-declaration.zh-Hant.md, section 6.1).
# "replication: G1".."G9" (WorldGenerationTests.cpp) are the World generation gate's
# (docs/architecture/target/v2/world-generation-gate-declaration.zh-Hant.md, section 8.1).
add_executable(gyo_net_tests TestMain.cpp HeaderTests.cpp ConnectionTests.cpp TransportTests.cpp LinkTests.cpp
    SessionTests.cpp ModuleTests.cpp ReplicationTests.cpp ScenarioTests.cpp InputTests.cpp ReconnectTests.cpp ConnectTargetTests.cpp ClockTests.cpp
    ResourceTests.cpp RollbackClientTests.cpp VisibilityTests.cpp PlacedTests.cpp
    BandwidthTests.cpp RelationshipReplicationTests.cpp ClientMessageTests.cpp DiffReplicationTests.cpp FieldCodecTests.cpp
    ChannelKindTests.cpp ChannelTests.cpp WorldGenerationTests.cpp)
# GYO::StateMachine: the "statesync:" cases join the state machine and the net Module as a product does (neither
# Module depends on the other).
target_link_libraries(gyo_net_tests PRIVATE GYO::Net GYO::StateMachine gyo_test_support doctest::doctest)
if(MSVC)
    # /bigobj: RelationshipReplicationTests.cpp exceeds MSVC's default section limit (C1128).
    target_compile_options(gyo_net_tests PRIVATE /W4 /permissive- /bigobj)
    target_compile_definitions(gyo_net_tests PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_net_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
foreach(group IN ITEMS header connection transport link handshake liveness module replication scenario input reconnect connect-target clock
    resource statesync k3 visibility placed bandwidth relationship spawn_budget diff fieldcodec channelkind channel)
    add_test(NAME net.${group} COMMAND gyo_net_tests "--test-case=${group}:*")
    set_tests_properties(net.${group} PROPERTIES LABELS "cpu" TIMEOUT 120
        FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
endforeach()
# The client's messages (save-loadout declaration 5.2): their case names have a space ("client message: ...").
add_test(NAME net.client-message COMMAND gyo_net_tests "--test-case=client message:*")
set_tests_properties(net.client-message PROPERTIES LABELS "cpu" TIMEOUT 120 FAIL_REGULAR_EXPRESSION "test cases: +0 [|]")
# Gate 2's bandwidth judgement counts bytes (not time) over 3 x 2 000 ticks of 9 Products: a longer timeout.
set_tests_properties(net.bandwidth PROPERTIES TIMEOUT 600)

# The CPU measurement of declaration section 6 (step 3b): run by hand on one host, not a ctest.
add_executable(gyo_net_budget NetBudget.cpp)
target_link_libraries(gyo_net_budget PRIVATE GYO::Net doctest::doctest)
if(MSVC)
    target_compile_options(gyo_net_budget PRIVATE /W4 /permissive-)
    target_compile_definitions(gyo_net_budget PRIVATE NOMINMAX)
else()
    target_compile_options(gyo_net_budget PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The compile-failure samples of the replication of relationships (net-relationship declaration 6.2, 8.1): the
# control must compile and each variant must fail with a static assertion that names its marker on the same line
# (tests/common/support/ExpectStaticAssert.cmake; the kernel's samples, tests/common/kernel/CMakeLists.txt, are the
# pattern). Checked by a test on every run (tests/common/support/CompileFailSample.cmake).
include("${GYO_REPOSITORY_ROOT}/tests/common/support/CompileFailSample.cmake")
function(gyo_net_compile_fail_samples label sample)
    file(GLOB includes LIST_DIRECTORIES true "${GYO_REPOSITORY_ROOT}/engine/*/include" "${GYO_REPOSITORY_ROOT}/engine/*/*/include")
    gyo_compile_fail_sample(${label} SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/${sample}"
        CONTROL GYO_NET_SAMPLE_ACCEPTED REASON "the net Module no longer rejects it"
        INCLUDES ${includes} VARIANTS ${ARGN})
endfunction()
gyo_net_compile_fail_samples(net.relationship_compile_fail ReplicateSample.cpp
    REPLICATE_CHILDREN:GYO_NET_REJECT_REPLICATE_RELATIONSHIP_TARGET
    REPLICATE_HELD_ITEMS:GYO_NET_REJECT_REPLICATE_RELATIONSHIP_TARGET)

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# NT-7: the net Module links the core libraries it uses and the Modules of its register row (world_time, rollback,
# authority, entity_ids), nothing else; no Module links it (the state machine's own link set is pinned by its tests).
# Set up once net.scenario passed (AGENTS §3, the time to set a guard; design review before PR-1, small thing 6).
function(gyo_expect_net_links)
    gyo_expect_links(gyo_net GYO::Base GYO::OS GYO::Time GYO::Kernel GYO::Orchestration GYO::WorldTime GYO::Rollback
        GYO::Authority GYO::EntityIds)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_net_links)
