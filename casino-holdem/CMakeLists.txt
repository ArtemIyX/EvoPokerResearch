find_package(Threads REQUIRED)
add_library(casino_holdem_rules src/rules.cpp src/analysis.cpp src/policy.cpp src/research.cpp)
find_package(Git QUIET)
if(Git_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                    OUTPUT_VARIABLE hold_em_revision OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(hold_em_revision MATCHES "^[0-9a-f]+$")
        target_compile_definitions(casino_holdem_rules PRIVATE "HOLD_EM_REVISION=\"${hold_em_revision}\"")
    endif()
endif()
target_include_directories(casino_holdem_rules PUBLIC include)
target_compile_features(casino_holdem_rules PUBLIC cxx_std_20)
target_link_libraries(casino_holdem_rules PRIVATE caribbean_stud_poker_rules Threads::Threads)
add_executable(casino_holdem src/main.cpp)
target_link_libraries(casino_holdem PRIVATE casino_holdem_rules)
if(MSVC)
    target_compile_options(casino_holdem_rules PRIVATE /W4 /utf-8)
else()
    target_compile_options(casino_holdem_rules PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(BUILD_TESTING)
    add_executable(casino_holdem_tests tests/tests.cpp)
    target_link_libraries(casino_holdem_tests PRIVATE casino_holdem_rules)
    add_test(NAME casino_holdem.rules COMMAND casino_holdem_tests rules)
    add_test(NAME casino_holdem.exact_reduced COMMAND casino_holdem_tests reduced)
    add_test(NAME casino_holdem.statistics COMMAND casino_holdem_tests statistics)
    set_tests_properties(casino_holdem.rules casino_holdem.exact_reduced casino_holdem.statistics
                         PROPERTIES LABELS unit)
    add_test(NAME casino_holdem.frequencies COMMAND casino_holdem_tests frequencies)
    set(policy_fixture "${CMAKE_CURRENT_BINARY_DIR}/holdem-policy-$<CONFIG>.bin")
    add_test(NAME casino_holdem.exact_full COMMAND casino_holdem_tests full "${policy_fixture}")
    set_tests_properties(casino_holdem.exact_full PROPERTIES FIXTURES_SETUP holdem_policy)
    set_tests_properties(casino_holdem.frequencies casino_holdem.exact_full PROPERTIES LABELS slow)
    add_test(NAME casino_holdem.simulation_cli COMMAND "${CMAKE_COMMAND}"
        "-DCLI=$<TARGET_FILE:casino_holdem>" "-DPOLICY=${policy_fixture}"
        "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/holdem-exports-$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/simulation.cmake")
    set_tests_properties(casino_holdem.simulation_cli PROPERTIES
                         FIXTURES_REQUIRED holdem_policy LABELS "smoke;slow")
    add_test(NAME casino_holdem.cli COMMAND "${CMAKE_COMMAND}"
        "-DCLI=$<TARGET_FILE:casino_holdem>" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.cmake")
    set_tests_properties(casino_holdem.cli PROPERTIES LABELS smoke)
endif()
