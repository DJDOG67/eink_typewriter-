cmake_minimum_required(VERSION 3.20)
project(eink_typewriter CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(EINK_BUILD_PC "Build SDL2 simulator" ON)

include(FetchContent)

file(GLOB EINK_CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/core/*.cpp)
add_library(eink_core STATIC ${EINK_CORE_SOURCES})
target_include_directories(eink_core PUBLIC ${CMAKE_SOURCE_DIR})
if(MSVC)
  target_compile_options(eink_core PRIVATE /W4 /utf-8)
else()
  target_compile_options(eink_core PRIVATE -Wall -Wextra)
endif()

FetchContent_Declare(doctest
  GIT_REPOSITORY https://github.com/doctest/doctest.git
  GIT_TAG v2.4.11)
FetchContent_GetProperties(doctest)
if(NOT doctest_POPULATED)
  FetchContent_Populate(doctest)
endif()

enable_testing()
file(GLOB EINK_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/*.cpp)
add_executable(eink_tests ${EINK_TEST_SOURCES})
target_include_directories(eink_tests PRIVATE ${doctest_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
target_link_libraries(eink_tests PRIVATE eink_core)
if(MSVC)
  target_compile_options(eink_tests PRIVATE /utf-8)
endif()
add_test(NAME eink_tests COMMAND eink_tests)
