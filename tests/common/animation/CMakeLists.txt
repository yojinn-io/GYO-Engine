# The animation Module's tests (docs/architecture/target/v2/animation.zh-Hant.md): Compile and Resolve on profiles
# written in the test, with Resolve's allocation count (gyo_animation_tests), and the gyo.animation_profile and
# gyo.animation_rules Data Contracts on contract/, read by the loaders through the asset store
# (gyo_animation_contract_tests). Offline: no World, no skeleton, no device.
add_executable(gyo_animation_tests ResolveTests.cpp CompileTests.cpp ResolveAllocationTests.cpp)
target_link_libraries(gyo_animation_tests PRIVATE GYO::Animation gyo_test_support doctest::doctest)

add_executable(gyo_animation_contract_tests AnimationContractTests.cpp)
target_link_libraries(gyo_animation_contract_tests PRIVATE GYO::Animation GYO::Asset gyo_test_support doctest::doctest)
target_compile_definitions(gyo_animation_contract_tests PRIVATE
    GYO_ANIMATION_CONTRACT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contract")

foreach(suite IN ITEMS gyo_animation_tests gyo_animation_contract_tests)
    if(MSVC)
        target_compile_options(${suite} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${suite} PRIVATE NOMINMAX)
    else()
        target_compile_options(${suite} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ${suite} COMMAND ${suite})
    set_tests_properties(${suite} PROPERTIES LABELS "cpu" TIMEOUT 60)
endforeach()

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant AN-1: the library links GYO::Base, GYO::Math, the asset loader interface and JSON only, so no
# skeleton, World or clock appears.
function(gyo_expect_animation_links)
    gyo_expect_links(gyo_animation GYO::Base GYO::Math GYO::Asset GYO::Json)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_animation_links)
