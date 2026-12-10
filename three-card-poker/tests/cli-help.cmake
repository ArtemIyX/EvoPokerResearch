execute_process(
    COMMAND "${CLI}" --help
    RESULT_VARIABLE status
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error_output
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

if(NOT status STREQUAL "0")
    message(FATAL_ERROR "--help exited with ${status}: ${error_output}")
endif()

if(NOT error_output STREQUAL "")
    message(FATAL_ERROR "--help wrote to stderr: ${error_output}")
endif()

if(NOT output MATCHES "Usage: three_card_poker \\[--help\\]"
   OR NOT output MATCHES "three_card_poker exact "
   OR NOT output MATCHES "three_card_poker solve "
   OR NOT output MATCHES "three_card_poker simulate "
   OR NOT output MATCHES "three_card_poker report ")
    message(FATAL_ERROR "--help did not print the expected usage: ${output}")
endif()

foreach(command IN ITEMS exact solve)
    execute_process(
        COMMAND "${CLI}" "${command}" --invalid
        RESULT_VARIABLE status
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error_output
    )
    if(NOT status STREQUAL "2" OR NOT output STREQUAL ""
       OR NOT error_output MATCHES "Invalid arguments")
        message(FATAL_ERROR "${command} accepted an invalid flag: ${status}: ${output}${error_output}")
    endif()
endforeach()
