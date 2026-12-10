function(check_output markers)
    execute_process(
        COMMAND "${CLI}" ${ARGN}
        RESULT_VARIABLE status
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error_output
    )
    if(NOT status STREQUAL "0" OR NOT error_output STREQUAL "")
        message(FATAL_ERROR "${ARGN} failed: ${status}: ${error_output}")
    endif()
    foreach(marker IN LISTS markers)
        string(FIND "${output}" "${marker}" position)
        if(position EQUAL -1)
            message(FATAL_ERROR "${ARGN} output lacked '${marker}': ${output}")
        endif()
    endforeach()
endfunction()

check_output("Exact Three Card Poker;Optimal (Ante, Play and Ante Bonus);Outcomes = 407170400"
    exact --policy optimal --wagers main)
check_output("Q-6-4 (Ante, Play and Ante Bonus);Concrete player hands = 22100;Action disagreements = 0"
    solve --objective main-ev)
