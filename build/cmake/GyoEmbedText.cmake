# gyo_embed_text(<target> FILE <file> NAMESPACE <namespace> FUNCTION <name> HEADER <header>): a data file carried in
# the program as bytes. Generates a source that defines `std::string_view <namespace>::<name>() noexcept`, giving the
# file's bytes as written, and adds it to <target>. <header> (found on <target>'s include path) declares the
# function; the generated source includes it, so the two agree. An edit to the file configures again.
function(gyo_embed_text target)
    cmake_parse_arguments(PARSE_ARGV 1 embed "" "FILE;NAMESPACE;FUNCTION;HEADER" "")
    foreach(argument IN ITEMS FILE NAMESPACE FUNCTION HEADER)
        if(NOT embed_${argument})
            message(FATAL_ERROR "gyo_embed_text(${target}): ${argument} is required")
        endif()
    endforeach()
    cmake_path(ABSOLUTE_PATH embed_FILE BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" OUTPUT_VARIABLE file)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
    file(READ "${file}" hex HEX)
    if(hex STREQUAL "")
        message(FATAL_ERROR "gyo_embed_text(${target}): ${file} is empty")
    endif()
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," GYO_EMBED_BYTES "${hex}")
    # Lines of 32 bytes: a large file is not one line of millions of characters to a compiler.
    string(REGEX REPLACE "((0x[0-9a-f][0-9a-f],){32})" "\\1\n" GYO_EMBED_BYTES "${GYO_EMBED_BYTES}")
    cmake_path(RELATIVE_PATH file BASE_DIRECTORY "${GYO_REPOSITORY_ROOT}" OUTPUT_VARIABLE GYO_EMBED_SOURCE)
    set(GYO_EMBED_NAMESPACE "${embed_NAMESPACE}")
    set(GYO_EMBED_FUNCTION "${embed_FUNCTION}")
    set(GYO_EMBED_HEADER "${embed_HEADER}")
    set(output "${CMAKE_CURRENT_BINARY_DIR}/generated/${embed_FUNCTION}.cpp")
    configure_file("${GYO_EMBED_TEXT_TEMPLATE}" "${output}" @ONLY)
    target_sources(${target} PRIVATE "${output}")
endfunction()
set(GYO_EMBED_TEXT_TEMPLATE "${CMAKE_CURRENT_LIST_DIR}/GyoEmbedText.cpp.in")
