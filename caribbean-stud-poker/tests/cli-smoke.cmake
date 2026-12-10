cmake_minimum_required(VERSION 3.22)

function(check_cli expected_status expected_output expected_error)
    execute_process(
        COMMAND "${CLI}" ${ARGN}
        RESULT_VARIABLE status
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error_output
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_STRIP_TRAILING_WHITESPACE
    )

    if(NOT status STREQUAL expected_status
       OR (expected_output STREQUAL "" AND NOT output STREQUAL "")
       OR (expected_error STREQUAL "" AND NOT error_output STREQUAL "")
       OR (NOT expected_error STREQUAL "" AND NOT error_output MATCHES "${expected_error}"))
        message(FATAL_ERROR
            "Unexpected CLI result for [${ARGN}]. Exit=${status}, stdout=[${output}], stderr=[${error_output}]")
    endif()
    foreach(pattern IN LISTS expected_output)
        if(NOT output MATCHES "${pattern}")
            message(FATAL_ERROR "CLI output for [${ARGN}] did not match [${pattern}]. stdout=[${output}]")
        endif()
    endforeach()
    set(cli_output "${output}" PARENT_SCOPE)
endfunction()

if(CASE STREQUAL "help")
    set(usage "Usage: caribbean_stud_poker [^\n]+\n +caribbean_stud_poker validate-deal P1 P2 P3 P4 P5 UPCARD H1 H2 H3 H4"
              "caribbean_stud_poker solve P1 P2 P3 P4 P5 UPCARD"
              "caribbean_stud_poker exact"
              "caribbean_stud_poker simulate --policy-file PATH --rounds N --seed U64")
    check_cli("0" "${usage}" "" --help)
    check_cli("0" "${usage}" "")
elseif(CASE STREQUAL "valid")
    check_cli("0" "^Valid Caribbean Stud Poker deal [(]evolution-caribbean-stud-v2[.]7[.]4[)][.]$" ""
        validate-deal 0 1 2 3 4 5 6 7 8 51)
    # The same ace-king hand switches action when only the upcard changes.
    check_cli("0" "Dealer completions: 163185;-161161/163185;Optimal action: Play$" ""
        solve 12 24 36 42 1 0)
    check_cli("0" "Dealer completions: 163185;-165473/163185;Optimal action: Fold$" ""
        solve 12 24 36 42 1 4)
elseif(CASE STREQUAL "invalid")
    check_cli("2" "" "Unknown command" invalid-command)
    check_cli("2" "" "requires 10 card IDs" validate-deal 0 1 2 3 4 5 6 7 8)
    check_cli("2" "" "requires 10 card IDs" validate-deal 0 1 2 3 4 5 6 7 8 9 10)
    check_cli("2" "" "card ID must be a decimal integer" validate-deal 0 1x 2 3 4 5 6 7 8 9)
    check_cli("2" "" "card ID must be a decimal integer" validate-deal -1 1 2 3 4 5 6 7 8 9)
    check_cli("2" "" "card ID must be in" validate-deal 0 1 2 3 4 5 6 7 8 52)
    check_cli("2" "" "duplicate card" validate-deal 0 1 2 3 4 5 6 7 8 5)
    check_cli("2" "" "requires 6 card IDs" solve 0 1 2 3 4)
    check_cli("2" "" "card ID must be in" solve 0 1 2 3 4 52)
    check_cli("2" "" "duplicate card" solve 0 1 2 3 4 4)
    check_cli("2" "" "accepts only --policy-out PATH" exact 1)
    check_cli("2" "" "accepts only --policy-out PATH" exact --policy-out)
    check_cli("2" "" "requires --policy-file" simulate --rounds 10000 --seed 42)
    check_cli("2" "" "missing value for --seed" simulate --policy-file test.bin --rounds 10000 --seed)
    check_cli("2" "" "duplicate option --seed" simulate --policy-file test.bin
        --rounds 10000 --seed 42 --seed 0)
    check_cli("2" "" "requires an unsigned 64-bit integer" simulate
        --policy-file test.bin --rounds 10000 --seed -1)
    check_cli("2" "" "requires an unsigned 64-bit integer" simulate
        --policy-file test.bin --rounds 10000 --seed 18446744073709551616)
    check_cli("2" "" "--rounds must be between" simulate --policy-file test.bin --rounds 0 --seed 0)
    check_cli("2" "" "unknown option --other" simulate --other)
    check_cli("1" "" "Simulation failed:" simulate
        --policy-file "${CMAKE_CURRENT_LIST_FILE}/missing.bin" --rounds 10000 --seed 42)
    check_cli("1" "" "Simulation failed:" simulate
        --policy-file "${CMAKE_CURRENT_LIST_FILE}" --rounds 10000 --seed 0)
elseif(CASE STREQUAL "exact")
    set(exact_checks "Player hands: 2598960"
                     "Visible states: 122151120"
                     "Full deals: 19933230517200"
                     "Optimal with dealer upcard"
                     "Optimal without dealer upcard"
                     "Wizard heuristic"
                     "Pair or better"
                     "Fold all"
                     "House edge / Ante"
                     "House edge / total main stake"
                     "EV gained from upcard / Ante"
                     "5[+]1 Bonus"
                     "-1742976/20358520")
    if(DEFINED POLICY_FILE)
        check_cli("0" "${exact_checks}" "" exact --policy-out "${POLICY_FILE}")
        if(NOT EXISTS "${POLICY_FILE}")
            message(FATAL_ERROR "exact did not write the policy table at ${POLICY_FILE}")
        endif()
    else()
        check_cli("0" "${exact_checks}" "" exact)
    endif()
elseif(CASE STREQUAL "simulation")
    if(NOT DEFINED POLICY_FILE OR NOT EXISTS "${POLICY_FILE}")
        message(FATAL_ERROR "The simulation smoke test requires the generated POLICY_FILE")
    endif()
    set(simulation_checks "Rounds: 10000"
                          "Seed: 42"
                          "Optimal with dealer upcard"
                          "Optimal without dealer upcard"
                          "Wizard heuristic"
                          "Pair or better"
                          "Fold all"
                          "Main net sum: -288\n  Main total stake: 20496"
                          "Main net sum: -260\n  Main total stake: 20540"
                          "Main net sum: -10000"
                          "Bonus net sum: 323"
                          "House edge / Ante"
                          "House edge / total main stake"
                          "95% CI"
                          "Paired EV gain from optimal with upcard / Ante"
                          "Bonus total stake: 10000"
                          "Hand category counts")
    check_cli("0" "${simulation_checks}" "" simulate --policy-file "${POLICY_FILE}"
        --rounds 10000 --seed 42)
    set(first_run "${cli_output}")
    check_cli("0" "${simulation_checks}" "" simulate --policy-file "${POLICY_FILE}"
        --rounds 10000 --seed 42)
    if(NOT cli_output STREQUAL first_run)
        message(FATAL_ERROR "Repeated seeded simulations did not produce identical output")
    endif()
else()
    message(FATAL_ERROR "Unknown CLI smoke case: ${CASE}")
endif()
