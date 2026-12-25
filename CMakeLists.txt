cmake_minimum_required(VERSION 3.20)
project(ember LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)          # -std=c++20, not gnu++20
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # compile_commands.json for clangd

# Default to Debug when nothing is chosen (single-config generators).
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------
# Sources: everything except main.cpp goes into a library, so the ember
# executable and the unit tests can both link it.
# CONFIGURE_DEPENDS: re-glob on every build, so new .cpp files are picked up
# without re-running cmake by hand.
# ---------------------------------------------------------------------------
file(GLOB EMBER_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
list(REMOVE_ITEM EMBER_SOURCES ${CMAKE_SOURCE_DIR}/src/main.cpp)

add_library(ember_core STATIC ${EMBER_SOURCES})
target_include_directories(ember_core PUBLIC ${CMAKE_SOURCE_DIR}/src)

# PUBLIC = applies to ember_core AND to everything that links it
# (the ember executable and every unit test), so all code gets the same
# warnings, sanitizers and debug switches.
target_compile_options(ember_core PUBLIC
  -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion
  $<$<CONFIG:Debug>:-O0 -g3 -fno-omit-frame-pointer -fsanitize=address,undefined>
  $<$<CONFIG:Release>:-O2 -DNDEBUG>
)
target_link_options(ember_core PUBLIC
  $<$<CONFIG:Debug>:-fsanitize=address,undefined>
)

# Opt-in VM debugging switches, e.g.  cmake -S . -B build -DEMBER_TRACE=ON
option(EMBER_TRACE     "Print every instruction and the stack as it runs" OFF)
option(EMBER_STRESS_GC "Run the GC on every allocation"                  OFF)
option(EMBER_LOG_GC    "Log GC activity"                                  OFF)
target_compile_definitions(ember_core PUBLIC
  $<$<BOOL:${EMBER_TRACE}>:DEBUG_TRACE>
  $<$<BOOL:${EMBER_STRESS_GC}>:DEBUG_STRESS_GC>
  $<$<BOOL:${EMBER_LOG_GC}>:DEBUG_LOG_GC>
)

# ---------------------------------------------------------------------------
# The interpreter
# ---------------------------------------------------------------------------
add_executable(ember src/main.cpp)
target_link_libraries(ember PRIVATE ember_core)

# ---------------------------------------------------------------------------
# Tests:  ctest --test-dir build --output-on-failure
# ---------------------------------------------------------------------------
enable_testing()

# .ember script tests, checked against "// expect:" comments.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME ember_suite
           COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/run_tests.py
                   $<TARGET_FILE:ember> ${CMAKE_SOURCE_DIR}/tests)
endif()

# C++ unit tests: each tests/unit/test_*.cpp becomes its own executable.
file(GLOB UNIT_TESTS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/unit/test_*.cpp)
foreach(test_src ${UNIT_TESTS})
  get_filename_component(test_name ${test_src} NAME_WE)
  add_executable(${test_name} ${test_src})
  target_link_libraries(${test_name} PRIVATE ember_core)
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()