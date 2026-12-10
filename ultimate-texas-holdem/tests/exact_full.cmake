function(check_cli expected pattern)
    execute_process(COMMAND "${CLI}" ${ARGN}
        TIMEOUT 120 RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
    if(NOT result STREQUAL "${expected}" OR NOT "${output}${error}" MATCHES "${pattern}")
        message(FATAL_ERROR "Unexpected CLI result ${result} for ${ARGN}\n${output}${error}")
    endif()
endfunction()

set(flop --street flop --hole 2c 2d --board Ah Ks 2h)
if(NOT EXISTS "${OUTPUT}/partial/partitions/0.uth")
    check_cli(0 "Covered 1/1755 partitions" exact --output-dir "${OUTPUT}/partial" --max-new-partitions 1)
endif()
check_cli(2 "requires complete exact checkpoints" solve ${flop} --exact-dir "${OUTPUT}/partial")
check_cli(0 "Optimal,27813810024000,-1215447575352,230977534970160.*Wait until flop,27813810024000,-8620524690736,180279699240960.*Wait until river,27813810024000,-17819409457120,155035259755200"
    exact --output-dir "${OUTPUT}/full" --workers 8)
check_cli(0 "Loaded 1755 of 1755 partitions. Solving 0"
    exact --output-dir "${OUTPUT}/full" --workers 1)
check_cli(0 "Best flop action: Play 2x" solve ${flop})
check_cli(0 "Saved flop action: Play 2x" solve ${flop} --exact-dir "${OUTPUT}/full")
check_cli(0 "Saved flop action: Play 2x" solve --street flop --hole 2h 2d --board 2s As Kc --exact-dir "${OUTPUT}/full")
check_cli(0 "Saved flop action: Check" solve --street flop --hole 2c 2d --board Ah Ks Qc --exact-dir "${OUTPUT}/full")
check_cli(0 "Starting hand: AKs.*Best preflop action: Play 4x" solve --street preflop --hole As Ks --exact-dir "${OUTPUT}/full")
