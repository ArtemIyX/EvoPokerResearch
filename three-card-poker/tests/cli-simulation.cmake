execute_process(
    COMMAND "${CLI}" simulate --rounds 10000 --seed 42 --policy q64 --workers 2
    RESULT_VARIABLE status
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error_output
)
if(NOT status STREQUAL "0" OR NOT error_output STREQUAL "")
    message(FATAL_ERROR "10K simulation failed: ${status}: ${error_output}")
endif()
foreach(marker IN ITEMS "Monte Carlo Three Card Poker" "Rounds = 10000" "Seed = 42"
                        "Policy = q64" "Workers = 2" "Player EV per round" "House edge per Ante")
    string(FIND "${output}" "${marker}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "10K simulation output lacked '${marker}': ${output}")
    endif()
endforeach()

function(check_invalid)
    execute_process(
        COMMAND "${CLI}" simulate ${ARGN}
        RESULT_VARIABLE status
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error_output
    )
    if(NOT status STREQUAL "2" OR NOT output STREQUAL ""
       OR NOT error_output MATCHES "Invalid arguments")
        message(FATAL_ERROR "Invalid simulation accepted: ${ARGN}: ${status}: ${output}${error_output}")
    endif()
endfunction()

check_invalid(--rounds 10000)
check_invalid(--rounds 0 --seed 42)
check_invalid(--rounds 1000000001 --seed 42)
check_invalid(--rounds 10000 --seed -1)
check_invalid(--rounds 10000 --rounds 2 --seed 42)
check_invalid(--rounds 10000 --seed 42 --workers 0)
check_invalid(--rounds 10000 --seed 42 --workers 65)
check_invalid(--rounds 10000 --seed 42 --workers 2 --reference)

execute_process(
    COMMAND "${CLI}" simulate --rounds 2 --seed 42 --policy always-fold
    RESULT_VARIABLE status
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error_output
)
if(NOT status STREQUAL "0" OR NOT error_output STREQUAL ""
   OR NOT output MATCHES "Player EV per round = -1[.][0-9]+ units [(]SE and approximate 95% CI unavailable[)]"
   OR NOT output MATCHES "House edge per amount staked = 100[.][0-9]+% [(]SE and approximate 95% CI unavailable[)]")
    message(FATAL_ERROR "Constant-payoff uncertainty was misreported: ${status}: ${output}${error_output}")
endif()
