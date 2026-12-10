find_package(Threads REQUIRED)
add_library(ultimate_texas_holdem_rules
    src/rules.cpp src/river.cpp src/flop.cpp src/preflop.cpp src/exact_checkpoint.cpp src/exact_run.cpp
    src/river_decision.cpp src/simulation.cpp src/simulation_report.cpp)
# Solver compatibility follows the implementation, independent of docs-only commits.
set(uth_solver_sources
    src/rules.cpp src/river.cpp src/flop.cpp src/preflop.cpp src/exact_checkpoint.cpp src/exact_run.cpp
    include/ultimate_texas_holdem/rules.hpp include/ultimate_texas_holdem/river.hpp
    include/ultimate_texas_holdem/flop.hpp include/ultimate_texas_holdem/preflop.hpp
    include/ultimate_texas_holdem/exact_checkpoint.hpp include/ultimate_texas_holdem/exact_run.hpp
    ../casino-holdem/src/rules.cpp ../casino-holdem/src/analysis.cpp
    ../casino-holdem/include/casino_holdem/rules.hpp ../casino-holdem/include/casino_holdem/analysis.hpp)
set(uth_solver_digests "")
foreach(source IN LISTS uth_solver_sources)
    set(file "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
    file(READ "${file}" contents)
    string(REPLACE "\r\n" "\n" contents "${contents}")
    string(SHA256 digest "${contents}")
    string(APPEND uth_solver_digests "${digest}")
endforeach()
string(SHA256 uth_solver_fingerprint "${uth_solver_digests}")
target_compile_definitions(ultimate_texas_holdem_rules PRIVATE "UTH_SOLVER_FINGERPRINT=\"${uth_solver_fingerprint}\"")
find_package(Git QUIET)
if(Git_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                    OUTPUT_VARIABLE uth_revision OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(uth_revision MATCHES "^[0-9a-f]+$")
        target_compile_definitions(ultimate_texas_holdem_rules PRIVATE "UTH_REVISION=\"${uth_revision}\"")
    endif()
endif()
target_include_directories(ultimate_texas_holdem_rules PUBLIC include)
target_compile_features(ultimate_texas_holdem_rules PUBLIC cxx_std_20)
target_link_libraries(ultimate_texas_holdem_rules PUBLIC casino_holdem_rules PRIVATE Threads::Threads)
if(MSVC)
    target_compile_options(ultimate_texas_holdem_rules PRIVATE /W4 /utf-8)
else()
    target_compile_options(ultimate_texas_holdem_rules PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(ultimate_texas_holdem src/main.cpp)
target_link_libraries(ultimate_texas_holdem PRIVATE ultimate_texas_holdem_rules)

if(BUILD_TESTING)
    add_executable(ultimate_texas_holdem_rules_tests tests/rules_tests.cpp)
    target_link_libraries(ultimate_texas_holdem_rules_tests PRIVATE ultimate_texas_holdem_rules)
    add_test(NAME ultimate_texas_holdem.rules COMMAND ultimate_texas_holdem_rules_tests)

    add_executable(ultimate_texas_holdem_river_tests tests/river_tests.cpp)
    target_link_libraries(ultimate_texas_holdem_river_tests PRIVATE ultimate_texas_holdem_rules)
    add_test(NAME ultimate_texas_holdem.river COMMAND ultimate_texas_holdem_river_tests)

    foreach(suite IN ITEMS flop preflop exact_checkpoint river_decision simulation simulation_report)
        add_executable(ultimate_texas_holdem_${suite}_tests tests/${suite}_tests.cpp)
        target_link_libraries(ultimate_texas_holdem_${suite}_tests PRIVATE ultimate_texas_holdem_rules)
        add_test(NAME ultimate_texas_holdem.${suite} COMMAND ultimate_texas_holdem_${suite}_tests)
    endforeach()
    set_tests_properties(ultimate_texas_holdem.rules ultimate_texas_holdem.river ultimate_texas_holdem.flop
        ultimate_texas_holdem.preflop ultimate_texas_holdem.exact_checkpoint ultimate_texas_holdem.river_decision
        ultimate_texas_holdem.simulation ultimate_texas_holdem.simulation_report PROPERTIES LABELS unit)
    add_test(NAME ultimate_texas_holdem.cli COMMAND "${CMAKE_COMMAND}"
        "-DCLI=$<TARGET_FILE:ultimate_texas_holdem>" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.cmake")
    set_tests_properties(ultimate_texas_holdem.cli PROPERTIES LABELS smoke)
    set(uth_exact_fixture "${CMAKE_CURRENT_BINARY_DIR}/exact-qa-${uth_solver_fingerprint}-$<CONFIG>")
    add_test(NAME ultimate_texas_holdem.exact_full COMMAND "${CMAKE_COMMAND}"
        "-DCLI=$<TARGET_FILE:ultimate_texas_holdem>" "-DOUTPUT=${uth_exact_fixture}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/exact_full.cmake")
    set_tests_properties(ultimate_texas_holdem.exact_full PROPERTIES
        LABELS slow FIXTURES_SETUP uth_exact_policy TIMEOUT 180)
    add_test(NAME ultimate_texas_holdem.simulation_replay
        COMMAND ultimate_texas_holdem_simulation_tests "${uth_exact_fixture}/full")
    set(uth_simulation_fixture "${CMAKE_CURRENT_BINARY_DIR}/simulation-qa-$<CONFIG>")
    add_test(NAME ultimate_texas_holdem.simulation_smoke COMMAND "${CMAKE_COMMAND}"
        "-DCLI=$<TARGET_FILE:ultimate_texas_holdem>" "-DPOLICY=${uth_exact_fixture}/full"
        "-DOUTPUT=${uth_simulation_fixture}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/simulation_smoke.cmake")
    set_tests_properties(ultimate_texas_holdem.simulation_smoke PROPERTIES FIXTURES_SETUP uth_simulation_sample)
    set_tests_properties(ultimate_texas_holdem.simulation_replay ultimate_texas_holdem.simulation_smoke
        PROPERTIES LABELS "smoke;slow" FIXTURES_REQUIRED uth_exact_policy TIMEOUT 90)

    find_package(Python3 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME ultimate_texas_holdem.report COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/report_smoke.py"
            "$<TARGET_FILE:ultimate_texas_holdem>"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_report.py"
            "${uth_exact_fixture}/full" "${uth_simulation_fixture}"
            "${CMAKE_CURRENT_BINARY_DIR}/report-qa-$<CONFIG>")
        set_tests_properties(ultimate_texas_holdem.report
            PROPERTIES LABELS "smoke;slow" FIXTURES_REQUIRED uth_simulation_sample TIMEOUT 90)
    endif()
endif()
