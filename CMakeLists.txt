cmake_minimum_required(VERSION 3.20)
project(eink_typewriter C CXX)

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
file(GLOB EINK_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/test_*.cpp)
add_executable(eink_tests ${EINK_TEST_SOURCES}
  ${CMAKE_SOURCE_DIR}/platform/pc/file_storage.cpp ${CMAKE_SOURCE_DIR}/platform/pc/config.cpp)
target_include_directories(eink_tests PRIVATE ${doctest_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
target_link_libraries(eink_tests PRIVATE eink_core)
if(MSVC)
  target_compile_options(eink_tests PRIVATE /utf-8)
else()
  target_compile_options(eink_tests PRIVATE -Wall -Wextra)
endif()
add_test(NAME eink_tests COMMAND eink_tests)

# 본명조(Source Han Serif KR, SIL OFL 1.1) — 빌드할 때 내려받고 저장소에는 넣지 않는다
set(EINK_FONT_BASE https://raw.githubusercontent.com/adobe-fonts/source-han-serif/release)
set(EINK_FONT_DIR ${CMAKE_SOURCE_DIR}/fonts)
foreach(pair "SubsetOTF/KR/SourceHanSerifKR-Regular.otf|SourceHanSerifKR-Regular.otf" "LICENSE.txt|LICENSE.txt")
  string(REPLACE "|" ";" pair_list "${pair}")
  list(GET pair_list 0 remote)
  list(GET pair_list 1 local)
  if(NOT EXISTS ${EINK_FONT_DIR}/${local})
    message(STATUS "Downloading ${remote}")
    file(DOWNLOAD ${EINK_FONT_BASE}/${remote} ${EINK_FONT_DIR}/${local}.part STATUS dl_status)
    list(GET dl_status 0 dl_code)
    if(dl_code EQUAL 0)
      file(RENAME ${EINK_FONT_DIR}/${local}.part ${EINK_FONT_DIR}/${local})
    else()
      file(REMOVE ${EINK_FONT_DIR}/${local}.part)
      message(WARNING "Font download failed (${dl_status}). Put ${local} into fonts/ by hand.")
    endif()
  endif()
endforeach()


# ---------------------------------------------------------------- 글자 그림 만들기 (fontgen)
add_library(eink_fontbuilder STATIC ${CMAKE_SOURCE_DIR}/tools/fontgen/font_builder.cpp)
target_include_directories(eink_fontbuilder PUBLIC ${CMAKE_SOURCE_DIR})
add_executable(fontgen ${CMAKE_SOURCE_DIR}/tools/fontgen/fontgen.cpp)
target_link_libraries(fontgen PRIVATE eink_fontbuilder)
if(MSVC)
  target_compile_options(eink_fontbuilder PRIVATE /utf-8)
  target_compile_options(fontgen PRIVATE /utf-8)
endif()

# ---------------------------------------------------------------- ESP32 펌웨어 로직 (PC에서 테스트)
file(GLOB EINK_FW_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/firmware/lib/eink_fw/*.cpp)
add_library(eink_fw STATIC ${EINK_FW_SOURCES})
target_include_directories(eink_fw PUBLIC ${CMAKE_SOURCE_DIR}/firmware/lib/eink_fw)
target_link_libraries(eink_fw PUBLIC eink_core)
file(GLOB EINK_FW_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/fw_*.cpp)
add_executable(eink_fw_tests ${EINK_FW_TEST_SOURCES})
target_include_directories(eink_fw_tests PRIVATE ${doctest_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
target_link_libraries(eink_fw_tests PRIVATE eink_fw eink_fontbuilder)
target_compile_definitions(eink_fw_tests PRIVATE EINK_FONT_PATH="${EINK_FONT_DIR}/SourceHanSerifKR-Regular.otf")
if(MSVC)
  target_compile_options(eink_fw PRIVATE /W4 /utf-8)
  target_compile_options(eink_fw_tests PRIVATE /utf-8)
else()
  target_compile_options(eink_fw PRIVATE -Wall -Wextra)
  target_compile_options(eink_fw_tests PRIVATE -Wall -Wextra -Wno-attributes -Wno-unused-function)
endif()
add_test(NAME eink_fw_tests COMMAND eink_fw_tests)

# Wokwi 가짜 칩을 PC에서 시험 (chip_init 이름을 바꿔 두 칩을 한 실행 파일에)
add_library(wokwi_chips STATIC
  ${CMAKE_SOURCE_DIR}/firmware/wokwi/chips/it8951.chip.c
  ${CMAKE_SOURCE_DIR}/firmware/wokwi/chips/mcp23017.chip.c)
set_source_files_properties(${CMAKE_SOURCE_DIR}/firmware/wokwi/chips/it8951.chip.c PROPERTIES COMPILE_DEFINITIONS "chip_init=it8951_chip_init")
set_source_files_properties(${CMAKE_SOURCE_DIR}/firmware/wokwi/chips/mcp23017.chip.c PROPERTIES COMPILE_DEFINITIONS "chip_init=mcp23017_chip_init")
set_target_properties(wokwi_chips PROPERTIES C_STANDARD 11 C_EXTENSIONS OFF)
if(NOT MSVC)
  target_compile_options(wokwi_chips PRIVATE -w)
endif()
target_sources(eink_fw_tests PRIVATE ${CMAKE_SOURCE_DIR}/tests/wokwi_mock.cpp)
target_include_directories(eink_fw_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(eink_fw_tests PRIVATE wokwi_chips)

# ---------------------------------------------------------------- PC 시뮬레이터
if(EINK_BUILD_PC)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST OFF CACHE BOOL "" FORCE)
  set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL2
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-2.30.9
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(SDL2)

  file(GLOB EINK_PC_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/platform/pc/*.cpp)
  add_executable(eink_sim WIN32 ${EINK_PC_SOURCES})
  target_include_directories(eink_sim PRIVATE ${CMAKE_SOURCE_DIR})
  if(TARGET SDL2::SDL2main)
    target_link_libraries(eink_sim PRIVATE SDL2::SDL2main)
  endif()
  target_link_libraries(eink_sim PRIVATE eink_core SDL2::SDL2-static)
  if(MSVC)
    target_compile_options(eink_sim PRIVATE /W4 /utf-8)
  else()
    target_compile_options(eink_sim PRIVATE -Wall -Wextra)
  endif()
  add_custom_command(TARGET eink_sim POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:eink_sim>/fonts
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${EINK_FONT_DIR}/SourceHanSerifKR-Regular.otf $<TARGET_FILE_DIR:eink_sim>/fonts/
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${EINK_FONT_DIR}/LICENSE.txt $<TARGET_FILE_DIR:eink_sim>/fonts/)
endif()
