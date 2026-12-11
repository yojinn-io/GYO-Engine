# The Kernel's basics with no window (docs/handbook/04-examples.ja.md): the default Modules only.
gyo_add_example(gyo_example_ecs_basics main.cpp GYO::Orchestration GYO::Kernel)
gyo_product_units(gyo_example_ecs_basics)
if(BUILD_TESTING)
    # Runs 8 frames and checks that 3 balls were spawned and 3 despawned.
    add_test(NAME ecs_basics.example COMMAND gyo_example_ecs_basics)
    set_tests_properties(ecs_basics.example PROPERTIES LABELS "cpu" TIMEOUT 60)
endif()
