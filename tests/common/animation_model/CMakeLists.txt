# The animation_model Module's tests (docs/architecture/target/v2/animation.zh-Hant.md sections 6 and 7): Bind,
# CheckCoverage and Evaluate on a skeleton of eight nodes and clips written in the test, with Evaluate's allocation
# count (gyo_animation_model_tests), and the gyo.bone_masks Data Contract on contract/, read by the loader through the
# asset store (gyo_animation_model_contract_tests). Offline: no World, no device.
add_executable(gyo_animation_model_tests EvaluateTests.cpp BindingTests.cpp EvaluateAllocationTests.cpp)
target_link_libraries(gyo_animation_model_tests PRIVATE GYO::AnimationModel GYO::Animation GYO::Model gyo_test_support doctest::doctest)

add_executable(gyo_animation_model_contract_tests BoneMasksContractTests.cpp)
target_link_libraries(gyo_animation_model_contract_tests PRIVATE GYO::AnimationModel GYO::Asset gyo_test_support doctest::doctest)
target_compile_definitions(gyo_animation_model_contract_tests PRIVATE
    GYO_BONE_MASKS_CONTRACT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/contract")

foreach(suite IN ITEMS gyo_animation_model_tests gyo_animation_model_contract_tests)
    if(MSVC)
        target_compile_options(${suite} PRIVATE /W4 /permissive- /utf-8)
        target_compile_definitions(${suite} PRIVATE NOMINMAX)
    else()
        target_compile_options(${suite} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ${suite} COMMAND ${suite})
    set_tests_properties(${suite} PROPERTIES LABELS "cpu" TIMEOUT 120)
endforeach()

include("${GYO_REPOSITORY_ROOT}/tests/common/support/ExpectLinks.cmake")
# Design Invariant AN-6: the library links the animation and model Modules, GYO::Base, GYO::Math, the asset loader
# interface and JSON only, so no World, clock or device appears.
function(gyo_expect_animation_model_links)
    gyo_expect_links(gyo_animation_model GYO::Base GYO::Math GYO::Animation GYO::Model GYO::Asset GYO::Json)
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gyo_expect_animation_model_links)
