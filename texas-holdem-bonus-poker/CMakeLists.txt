cmake_minimum_required(VERSION 3.22)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(texas_holdem_bonus_poker LANGUAGES CXX)
    include(CTest)
    set(CMAKE_CXX_EXTENSIONS OFF)
    add_subdirectory(../three-card-poker dependencies/three-card-poker EXCLUDE_FROM_ALL)
    add_subdirectory(../caribbean-stud-poker dependencies/caribbean-stud-poker EXCLUDE_FROM_ALL)
    add_subdirectory(../casino-holdem dependencies/casino-holdem EXCLUDE_FROM_ALL)
endif()

find_package(Threads REQUIRED)
add_library(thbp_rules src/rules.cpp src/exact.cpp src/simulation.cpp)
target_link_libraries(thbp_rules PRIVATE Threads::Threads)
target_include_directories(thbp_rules PUBLIC include)
target_compile_features(thbp_rules PUBLIC cxx_std_20)
target_link_libraries(thbp_rules PUBLIC casino_holdem_rules)
if(MSVC)
    target_compile_options(thbp_rules PRIVATE /W4 /utf-8)
else()
    target_compile_options(thbp_rules PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(thbp_cli src/main.cpp)
target_link_libraries(thbp_cli PRIVATE thbp_rules)

if(BUILD_TESTING)
    add_executable(thbp_tests tests/tests.cpp)
    target_link_libraries(thbp_tests PRIVATE thbp_rules)
    add_test(NAME thbp.rules COMMAND thbp_tests)
    add_test(NAME thbp.cli_help COMMAND thbp_cli --help)
    set_tests_properties(thbp.rules thbp.cli_help PROPERTIES LABELS thbp)
    set(thbp_qa "${CMAKE_CURRENT_BINARY_DIR}/qa-$<CONFIG>")
    add_test(NAME thbp.exact_fixture COMMAND thbp_cli exact 8 "${thbp_qa}/exact")
    set_tests_properties(thbp.exact_fixture PROPERTIES
        LABELS "thbp;slow" FIXTURES_SETUP thbp_policy TIMEOUT 600)
    add_test(NAME thbp.simulation_smoke COMMAND "${CMAKE_COMMAND}"
        "-DCLI=$<TARGET_FILE:thbp_cli>" "-DQA=${thbp_qa}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke.cmake")
    set_tests_properties(thbp.simulation_smoke PROPERTIES
        LABELS "thbp;smoke" FIXTURES_REQUIRED thbp_policy FIXTURES_SETUP thbp_smoke TIMEOUT 60)
    find_package(Python3 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME thbp.report COMMAND "${Python3_EXECUTABLE}" -B
                 "${CMAKE_CURRENT_SOURCE_DIR}/tests/report_smoke.py"
                 "${CMAKE_CURRENT_SOURCE_DIR}" "${thbp_qa}")
        set_tests_properties(thbp.report PROPERTIES
            LABELS "thbp;smoke" FIXTURES_REQUIRED thbp_smoke TIMEOUT 60)
    endif()
endif()
