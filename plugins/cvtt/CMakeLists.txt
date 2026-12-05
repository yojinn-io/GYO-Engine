# The cvtt Plugin (config/plugins.csv; docs/architecture/target/v2/cvtt.zh-Hant.md): compressed textures with mip levels
# for the products that carry it. Its build-time tool, cvtt.texture, turns a product's "image"/"png" catalog entries
# into "image"/"ktx2" (BC7, BC5 for normal maps, the mip chain) or keeps them, through asset processing's command line
# contract (docs/architecture/target/v2/asset.zh-Hant.md section 10); its unit registers image's Ktx2Loader.
#
# Convection Texture Tools (cvtt, MIT; the BC7 encoder Godot uses) appears only in src/adapters/cvtt/ and is linked
# only by the tool's library, never by the unit a product links (Design Invariant CV-1).
include(FetchContent)

# cvtt at a commit (the one Godot's thirdparty/cvtt is of), checked by its SHA-256 so the fetched content cannot move.
FetchContent_Declare(cvtt
    URL https://github.com/elasota/ConvectionKernels/archive/350416daa4e98f1c17ffc273b134d0120a2ef230.tar.gz
    URL_HASH SHA256=955df000fff2480962509bfbea767bb1c53b5b29883aba94ad832ad42f075803
)
FetchContent_MakeAvailable(cvtt)

# The encoder's sources: every ConvectionKernels_*.cpp but the single-file build (Godot's file list).
file(GLOB gyo_cvtt_sources "${cvtt_SOURCE_DIR}/ConvectionKernels_*.cpp")
list(FILTER gyo_cvtt_sources EXCLUDE REGEX "ConvectionKernels_SingleFile\\.cpp$")
add_library(gyo_cvtt_kernels STATIC ${gyo_cvtt_sources})
target_include_directories(gyo_cvtt_kernels SYSTEM PUBLIC "${cvtt_SOURCE_DIR}")
target_compile_features(gyo_cvtt_kernels PUBLIC cxx_std_20)
target_compile_options(gyo_cvtt_kernels PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>)

# The unit a product links: no cvtt.
add_library(gyo_cvtt STATIC src/CvttPlugin.cpp)
add_library(GYO::Cvtt ALIAS gyo_cvtt)
target_include_directories(gyo_cvtt PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(gyo_cvtt PUBLIC cxx_std_20)
target_link_libraries(gyo_cvtt PUBLIC GYO::Orchestration)
gyo_link_registered_dependencies(cvtt)

# The tool's library (the processing and the adapter), linked by the tool and the tests.
add_library(gyo_cvtt_texture STATIC src/TextureProcess.cpp src/adapters/cvtt/CvttEncode.cpp)
target_include_directories(gyo_cvtt_texture PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(gyo_cvtt_texture PUBLIC cxx_std_20)
target_link_libraries(gyo_cvtt_texture PUBLIC GYO::Image GYO::Asset GYO::Base PRIVATE gyo_cvtt_kernels)

# The tool runs on the build machine; a cross build is given one built for it.
set(GYO_CVTT_TOOL_EXECUTABLE "" CACHE FILEPATH "An existing native cvtt texture tool (needed when cross compiling)")
if(GYO_CVTT_TOOL_EXECUTABLE)
    if(NOT EXISTS "${GYO_CVTT_TOOL_EXECUTABLE}")
        message(FATAL_ERROR "GYO_CVTT_TOOL_EXECUTABLE does not exist: ${GYO_CVTT_TOOL_EXECUTABLE}")
    endif()
    set(gyo_cvtt_tool "${GYO_CVTT_TOOL_EXECUTABLE}")
    set(gyo_cvtt_tool_dependency "${GYO_CVTT_TOOL_EXECUTABLE}")
else()
    if(CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR "Cross compiling the cvtt Plugin needs GYO_CVTT_TOOL_EXECUTABLE built for the host")
    endif()
    add_executable(gyo_cvtt_texture_tool src/TextureTool.cpp)
    target_link_libraries(gyo_cvtt_texture_tool PRIVATE gyo_cvtt_texture GYO::IO)
    set(gyo_cvtt_tool "$<TARGET_FILE:gyo_cvtt_texture_tool>")
    set(gyo_cvtt_tool_dependency gyo_cvtt_texture_tool)
endif()

foreach(target gyo_cvtt gyo_cvtt_texture)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

# Only products carrying cvtt use it (UNIT). PNG has a runtime loader, so no gyo_require_content_processor: a product
# without cvtt deploys its PNG as it is.
gyo_register_content_processor(NAME cvtt.texture VERSION 1 UNIT cvtt TYPE image FROM png TO ktx2
    COMMAND "${gyo_cvtt_tool}" --process
    DEPENDS ${gyo_cvtt_tool_dependency})

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
