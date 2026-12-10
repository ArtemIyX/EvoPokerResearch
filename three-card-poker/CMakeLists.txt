if(MSVC)
    add_compile_options(/W4)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(Threads REQUIRED)

add_library(three_card_poker_rules STATIC
    src/evaluation_cache.cpp
    src/exact.cpp
    src/hand_evaluation.cpp
    src/settlement.cpp
    src/simulation.cpp
)
target_include_directories(three_card_poker_rules PUBLIC include)
target_compile_features(three_card_poker_rules PUBLIC cxx_std_20)
target_link_libraries(three_card_poker_rules PRIVATE Threads::Threads)

add_executable(three_card_poker
    src/main.cpp
    src/report_cli.cpp
    src/report_data.cpp
    src/report_format.cpp
    src/simulation_cli.cpp
)
target_link_libraries(three_card_poker PRIVATE three_card_poker_rules)

find_package(Git QUIET)
set(report_revision_header "${CMAKE_CURRENT_BINARY_DIR}/generated/report_revision.hpp")
add_custom_target(three_card_poker_report_revision
    COMMAND "${CMAKE_COMMAND}"
        "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
        "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DOUTPUT_HEADER=${report_revision_header}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/report-revision.cmake"
    BYPRODUCTS "${report_revision_header}"
    VERBATIM
)
add_dependencies(three_card_poker three_card_poker_report_revision)
target_include_directories(three_card_poker PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

if(BUILD_TESTING)
    add_executable(three_card_poker_rules_tests tests/rules_tests.cpp)
    target_link_libraries(three_card_poker_rules_tests PRIVATE three_card_poker_rules)
    foreach(suite IN ITEMS hands settlement enumeration)
        add_test(NAME three_card_poker.${suite} COMMAND three_card_poker_rules_tests ${suite})
        set_tests_properties(three_card_poker.${suite} PROPERTIES LABELS unit)
    endforeach()

    add_executable(three_card_poker_exact_tests tests/exact_tests.cpp)
    target_link_libraries(three_card_poker_exact_tests PRIVATE three_card_poker_rules)
    add_test(NAME three_card_poker.exact_small COMMAND three_card_poker_exact_tests small)
    set_tests_properties(three_card_poker.exact_small PROPERTIES LABELS unit)
    add_test(NAME three_card_poker.exact_full COMMAND three_card_poker_exact_tests full)
    set_tests_properties(three_card_poker.exact_full PROPERTIES LABELS slow)
    add_test(NAME three_card_poker.exact_parity COMMAND three_card_poker_exact_tests parity)
    set_tests_properties(three_card_poker.exact_parity PROPERTIES LABELS slow)

    add_executable(three_card_poker_simulation_tests tests/simulation_tests.cpp)
    target_link_libraries(three_card_poker_simulation_tests PRIVATE three_card_poker_rules)
    add_test(NAME three_card_poker.simulation_deterministic
        COMMAND three_card_poker_simulation_tests deterministic)
    set_tests_properties(three_card_poker.simulation_deterministic PROPERTIES LABELS unit)
    add_test(NAME three_card_poker.simulation_statistical
        COMMAND three_card_poker_simulation_tests statistical)
    set_tests_properties(three_card_poker.simulation_statistical PROPERTIES LABELS slow)
    add_test(NAME three_card_poker.simulation_parity COMMAND three_card_poker_simulation_tests parity)
    set_tests_properties(three_card_poker.simulation_parity PROPERTIES LABELS slow)

    add_test(
        NAME three_card_poker.cli_help
        COMMAND "${CMAKE_COMMAND}"
            "-DCLI=$<TARGET_FILE:three_card_poker>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli-help.cmake"
    )
    set_tests_properties(three_card_poker.cli_help PROPERTIES LABELS smoke)

    add_test(
        NAME three_card_poker.cli_exact
        COMMAND "${CMAKE_COMMAND}"
            "-DCLI=$<TARGET_FILE:three_card_poker>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli-exact.cmake"
    )
    set_tests_properties(three_card_poker.cli_exact PROPERTIES LABELS "smoke;slow")

    add_test(
        NAME three_card_poker.cli_simulation
        COMMAND "${CMAKE_COMMAND}"
            "-DCLI=$<TARGET_FILE:three_card_poker>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli-simulation.cmake"
    )
    set_tests_properties(three_card_poker.cli_simulation PROPERTIES LABELS smoke)

    add_test(
        NAME three_card_poker.cli_report
        COMMAND "${CMAKE_COMMAND}"
            "-DCLI=$<TARGET_FILE:three_card_poker>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli-report.cmake"
    )
    set_tests_properties(three_card_poker.cli_report PROPERTIES LABELS "smoke;slow")
endif()
