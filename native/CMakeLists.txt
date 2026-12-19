cmake_minimum_required(VERSION 3.21)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
project(skyroads C)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION")
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION" SKYROADS_VERSION LIMIT_COUNT 1)
if(NOT SKYROADS_VERSION MATCHES "^[0-9]+[.][0-9]+[.][0-9]+(-[a-zA-Z0-9.-]+)?$")
  message(FATAL_ERROR "Invalid SkyRoads VERSION")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

option(SKYROADS_SYSTEM_SDL "Use an installed SDL3 instead of building it" OFF)
option(SKYROADS_PREFER_STATIC_SDL "With a system SDL3, link SDL3::SDL3-static when available" ON)
option(SKYROADS_MUSIC "Play MUZAX.LZS through Nuked OPL3" ON)
include(FetchContent)

if(SKYROADS_SYSTEM_SDL)
  find_package(SDL3 CONFIG REQUIRED)
  if(SKYROADS_PREFER_STATIC_SDL AND TARGET SDL3::SDL3-static)
    add_library(skyroads_sdl INTERFACE)
    target_link_libraries(skyroads_sdl INTERFACE SDL3::SDL3-static)
    message(STATUS "SDL3: linking static system library")
  endif()
else()
  # SDLActivity loads libSDL3.so and libmain.so. Desktop builds embed SDL.
  if(ANDROID)
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
  else()
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
  endif()
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_TESTS OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.18
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(SDL3)
endif()

if(NOT TARGET skyroads_sdl)
  add_library(skyroads_sdl INTERFACE)
  target_link_libraries(skyroads_sdl INTERFACE SDL3::SDL3)
endif()

# Only the ZIP reader and inflater are needed. Keep releases self-contained.
FetchContent_Declare(miniz
  URL https://codeload.github.com/richgel999/miniz/tar.gz/refs/tags/3.1.0
  URL_HASH SHA256=09569fc19d060ac9f5999ba9356728c2494ebe6a24ac0eb0a6b6ae3d396cfea6
)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(BUILD_SHARED_LIBS OFF)
FetchContent_MakeAvailable(miniz)
target_compile_definitions(miniz PUBLIC MINIZ_NO_DEFLATE_APIS MINIZ_NO_ZLIB_APIS)

# Everything except the SDL front-end: pure C, no platform dependencies.
add_library(srcore STATIC
  src/common.c
  src/data.c
  src/lzs.c
  src/pcx.c
  src/roads.c
  src/gauge.c
  src/trekdat.c
  src/assets.c
  src/render.c
  src/sim.c
  src/game.c
  src/audio.c
  src/session.c
  src/touch.c
  src/ui.c
)
target_include_directories(srcore PUBLIC src)
target_link_libraries(srcore PRIVATE miniz)

if(SKYROADS_MUSIC)
  FetchContent_Declare(nuked_opl3
    URL https://codeload.github.com/nukeykt/Nuked-OPL3/tar.gz/267ec689abd2792469698a85bec1ebb4d57254ce
    URL_HASH SHA256=718015e55df5be039a6539c49dc2cbe60285009a4c165ed6cdbb220973f295f7
  )
  FetchContent_MakeAvailable(nuked_opl3)
  add_library(opl3 STATIC ${nuked_opl3_SOURCE_DIR}/opl3.c)
  target_include_directories(opl3 PUBLIC ${nuked_opl3_SOURCE_DIR})
  target_compile_definitions(srcore PUBLIC SR_MUSIC)
  target_link_libraries(srcore PRIVATE opl3)
  configure_file(${nuked_opl3_SOURCE_DIR}/LICENSE LICENSE-Nuked-OPL3.txt COPYONLY)
endif()

if(ANDROID)
  add_library(skyroads SHARED src/main.c)
  set_target_properties(skyroads PROPERTIES OUTPUT_NAME main)
else()
  add_executable(skyroads src/main.c)
endif()
target_compile_definitions(skyroads PRIVATE SR_VERSION="${SKYROADS_VERSION}")
target_link_libraries(skyroads PRIVATE srcore skyroads_sdl)
if(ANDROID)
  target_compile_options(srcore PRIVATE -Wall -Wextra -Wshadow)
  target_compile_options(skyroads PRIVATE -Wall -Wextra -Wshadow -Wno-unused-parameter)
  target_link_libraries(skyroads PRIVATE m)
  configure_file(${miniz_SOURCE_DIR}/LICENSE LICENSE-miniz.txt COPYONLY)
  return()
endif()
install(TARGETS skyroads RUNTIME DESTINATION .)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../README.md" "${CMAKE_CURRENT_SOURCE_DIR}/../LICENSE" DESTINATION .)
install(FILES "${miniz_SOURCE_DIR}/LICENSE" DESTINATION . RENAME LICENSE-miniz.txt)
if(NOT SKYROADS_SYSTEM_SDL)
  install(FILES "${sdl3_SOURCE_DIR}/LICENSE.txt" DESTINATION . RENAME LICENSE-SDL3.txt)
endif()
if(SKYROADS_MUSIC)
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/LICENSE-Nuked-OPL3.txt" DESTINATION .)
endif()

# Headless tools: renderer for regression diffs, data file inspector.
add_executable(dumplevel tools/dumplevel.c)
target_link_libraries(dumplevel PRIVATE srcore)

add_executable(lzsinfo tools/lzsinfo.c)
target_link_libraries(lzsinfo PRIVATE srcore)

# Headless ship simulation: DEMO.REC replay and smoke runs.
add_executable(simtrace tools/simtrace.c)
target_link_libraries(simtrace PRIVATE srcore)

include(CTest)
set(SKYROADS_DATA_DIR "" CACHE PATH "Optional DOS folder for local integration tests")
if(BUILD_TESTING)
  add_executable(session_test tests/session_test.c)
  target_link_libraries(session_test PRIVATE srcore)
  add_test(NAME session COMMAND session_test)
  add_test(NAME version COMMAND skyroads --version)
  set_tests_properties(version PROPERTIES PASS_REGULAR_EXPRESSION "SkyRoads Remastered v${SKYROADS_VERSION}")
  add_test(NAME license COMMAND skyroads --license)
  set_tests_properties(license PROPERTIES PASS_REGULAR_EXPRESSION "GPL-3[.]0-or-later")
  add_test(NAME launcher COMMAND skyroads --saves test-save --frames 2 --shot launcher.bmp)
  set_tests_properties(launcher PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
  find_package(Python3 QUIET COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME zip COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/zip_test.py"
             $<TARGET_FILE:skyroads> $<TARGET_FILE:session_test> "${SKYROADS_DATA_DIR}")
    set_tests_properties(zip PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
  endif()
  if(SKYROADS_DATA_DIR)
    add_test(NAME game_data COMMAND session_test "${SKYROADS_DATA_DIR}")
    add_test(NAME demo COMMAND skyroads "${SKYROADS_DATA_DIR}" --saves test-save --demo --frames 24 --shot demo.bmp)
    set_tests_properties(demo PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
  endif()
endif()

foreach(t srcore skyroads dumplevel lzsinfo simtrace session_test)
  if(NOT TARGET ${t})
    continue()
  endif()
  if(MSVC)
    target_compile_options(${t} PRIVATE /W4)
  else()
    target_compile_options(${t} PRIVATE -Wall -Wextra -Wshadow -Wno-unused-parameter)
    target_link_libraries(${t} PRIVATE m)
  endif()
endforeach()
