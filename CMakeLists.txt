cmake_minimum_required(VERSION 3.22)

project(evo_poker LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
add_subdirectory(three-card-poker)
add_subdirectory(caribbean-stud-poker)
add_subdirectory(casino-holdem)
add_subdirectory(two-hand-casino-holdem)
add_subdirectory(ultimate-texas-holdem)
add_subdirectory(texas-holdem-bonus-poker)
