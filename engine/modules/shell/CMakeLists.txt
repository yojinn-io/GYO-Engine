# The command layer (docs/architecture/target/v2/shell.zh-Hant.md): operations registered once with their name,
# parameters and handler, called by name from any front end; the checks of a call, the JSON Schema and the command
# line all come from the one description of the parameters. A library (config/modules.csv library_only=yes): no
# registration unit, in no World.
add_library(gyo_shell STATIC
    src/CommandLine.cpp
    src/Operation.cpp
    src/Schema.cpp
    src/ValueShape.cpp
    src/WholeNumber.cpp
)
add_library(GYO::Shell ALIAS gyo_shell)

target_include_directories(gyo_shell PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Links to core are written here; links to other Modules come from config/modules.csv (O-6): json only (SH-6).
target_link_libraries(gyo_shell PUBLIC GYO::Base)
gyo_link_registered_dependencies(shell)
target_compile_features(gyo_shell PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(gyo_shell PRIVATE /W4 /permissive-)
else()
    target_compile_options(gyo_shell PRIVATE -Wall -Wextra -Wpedantic)
endif()
