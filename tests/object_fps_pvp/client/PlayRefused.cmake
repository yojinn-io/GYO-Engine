# The Client with --play REQUEST, which is not a request: it ends with 2 and says why.
execute_process(COMMAND "${PROGRAM}" --play "${REQUEST}" RESULT_VARIABLE code OUTPUT_VARIABLE output ERROR_VARIABLE output)
if(NOT code EQUAL 2)
    message(FATAL_ERROR "ended with ${code}, not 2: ${output}")
endif()
if(NOT output MATCHES "gyo.play_request")
    message(FATAL_ERROR "does not say why: ${output}")
endif()
