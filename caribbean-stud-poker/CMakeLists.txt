if(MSVC)
    add_compile_options(/W4)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(caribbean_stud_poker_rules STATIC
    src/deal.cpp
    src/exact.cpp
    src/exact_count.cpp
    src/hand_counts.cpp
    src/hand_evaluation.cpp
    src/policy_table.cpp
    src/settlement.cpp
    src/simulation.cpp
)
target_include_directories(caribbean_stud_poker_rules PUBLIC include)
target_compile_features(caribbean_stud_poker_rules PUBLIC cxx_std_20)

add_executable(caribbean_stud_poker src/main.cpp src/exact_cli.cpp src/simulation_cli.cpp)
target_link_libraries(caribbean_stud_poker PRIVATE caribbean_stud_poker_rules)

if(BUILD_TESTING)
    foreach(suite IN ITEMS deal hand_evaluation settlement simulation)
        add_executable(caribbean_stud_poker_${suite}_tests tests/${suite}_tests.cpp)
        target_link_libraries(caribbean_stud_poker_${suite}_tests PRIVATE caribbean_stud_poker_rules)
        add_test(NAME caribbean_stud_poker.${suite} COMMAND caribbean_stud_poker_${suite}_tests)
        set_tests_properties(caribbean_stud_poker.${suite} PROPERTIES LABELS unit)
    endforeach()

    add_executable(caribbean_stud_poker_hand_counts_tests tests/hand_counts_tests.cpp)
    target_link_libraries(caribbean_stud_poker_hand_counts_tests PRIVATE caribbean_stud_poker_rules)
    foreach(suite IN ITEMS five bonus)
        add_test(NAME caribbean_stud_poker.count_${suite}
            COMMAND caribbean_stud_poker_hand_counts_tests ${suite})
        set_tests_properties(caribbean_stud_poker.count_${suite} PROPERTIES LABELS slow)
    endforeach()

    add_executable(caribbean_stud_poker_exact_tests tests/exact_tests.cpp)
    target_link_libraries(caribbean_stud_poker_exact_tests PRIVATE caribbean_stud_poker_rules)
    add_test(NAME caribbean_stud_poker.exact_reduced COMMAND caribbean_stud_poker_exact_tests reduced)
    set_tests_properties(caribbean_stud_poker.exact_reduced PROPERTIES LABELS unit)
    add_test(NAME caribbean_stud_poker.exact_full COMMAND caribbean_stud_poker_exact_tests full)
    set_tests_properties(caribbean_stud_poker.exact_full PROPERTIES LABELS slow)

    add_executable(caribbean_stud_poker_policy_table_tests tests/policy_table_tests.cpp)
    target_link_libraries(caribbean_stud_poker_policy_table_tests PRIVATE caribbean_stud_poker_rules)
    add_test(NAME caribbean_stud_poker.policy_table COMMAND caribbean_stud_poker_policy_table_tests)
    set_tests_properties(caribbean_stud_poker.policy_table PROPERTIES LABELS slow)

    foreach(case IN ITEMS help valid invalid)
        add_test(NAME caribbean_stud_poker.cli_${case}
            COMMAND "${CMAKE_COMMAND}"
                "-DCLI=$<TARGET_FILE:caribbean_stud_poker>"
                "-DCASE=${case}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli-smoke.cmake"
        )
        set_tests_properties(caribbean_stud_poker.cli_${case} PROPERTIES LABELS smoke)
    endforeach()

    set(smoke_policy_file "${CMAKE_CURRENT_BINARY_DIR}/smoke-policy-$<CONFIG>.bin")
    foreach(case IN ITEMS exact simulation)
        add_test(NAME caribbean_stud_poker.cli_${case}
            COMMAND "${CMAKE_COMMAND}"
                "-DCLI=$<TARGET_FILE:caribbean_stud_poker>"
                "-DCASE=${case}"
                "-DPOLICY_FILE=${smoke_policy_file}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli-smoke.cmake"
        )
        set_tests_properties(caribbean_stud_poker.cli_${case} PROPERTIES LABELS "smoke;slow")
    endforeach()
    set_tests_properties(caribbean_stud_poker.cli_exact PROPERTIES FIXTURES_SETUP caribbean_stud_policy)
    set_tests_properties(caribbean_stud_poker.cli_simulation PROPERTIES
        FIXTURES_REQUIRED caribbean_stud_policy)
endif()
