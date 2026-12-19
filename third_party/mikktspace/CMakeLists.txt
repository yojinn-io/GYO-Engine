include(FetchContent)

# MikkTSpace, the tangent space the model Module generates for meshes
# (engine/modules/model, GenerateTangents): the reference implementation by
# Morten S. Mikkelsen, the one normal-map bakers follow. Only gyo_model links
# it, privately, and only its adapter src/adapters/mikktspace/ includes the
# header: Design Invariant MD-1 of docs/architecture/target/v2/model.zh-Hant.md.
# Two files, mikktspace.h and mikktspace.c, fetched from the author's
# repository (github.com/mmikk/MikkTSpace) at a commit (not a branch) and
# checked by their SHA-256, so the fetched content cannot move. zlib licence
# (the files' own header).
set(GYO_MIKKTSPACE_COMMIT 3e895b49d05ea07e4c2133156cfa94369e19e409)
FetchContent_Declare(mikktspace_header
    URL https://raw.githubusercontent.com/mmikk/MikkTSpace/${GYO_MIKKTSPACE_COMMIT}/mikktspace.h
    URL_HASH SHA256=17fc433894f24c73753d548086cc4d8c5c0379f4a6edfb98b5da243e4f0bc3d0
    DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_Declare(mikktspace_source
    URL https://raw.githubusercontent.com/mmikk/MikkTSpace/${GYO_MIKKTSPACE_COMMIT}/mikktspace.c
    URL_HASH SHA256=de87e74107df766ce68108801262bd8d53899414236b59810509a8fc2a51e288
    DOWNLOAD_NO_EXTRACT TRUE
)
FetchContent_MakeAvailable(mikktspace_header mikktspace_source)

add_library(gyo_mikktspace STATIC ${mikktspace_source_SOURCE_DIR}/mikktspace.c)
# mikktspace.c includes "mikktspace.h" from its own directory first; the header
# lives in another fetched directory, so it is put on the path.
target_include_directories(gyo_mikktspace SYSTEM PUBLIC ${mikktspace_header_SOURCE_DIR})
set_target_properties(gyo_mikktspace PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES)
# The fetched code is not ours to change: its warnings are not this project's
# to count (the CI's warning baseline counts every compiled file).
if(MSVC)
    target_compile_options(gyo_mikktspace PRIVATE /w)
else()
    target_compile_options(gyo_mikktspace PRIVATE -w)
endif()

# The license the code above ships under, for the package notices (build/cmake/GyoLicenses.cmake). The fetched
# files carry it in their header comment; LICENSE.txt is that text, verbatim.
gyo_third_party_license(gyo_mikktspace NAME "MikkTSpace" FILES LICENSE.txt)
