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
  # Build SDL3 statically so the resulting binary runs on machines without
  # SDL installed (e.g. built in the devcontainer, run on the host).
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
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

# Everything except the SDL front-end: pure C, no platform dependencies.
add_library(srcore STATIC
  src/common.c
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
  src/ui.c
)
target_include_directories(srcore PUBLIC src)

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

add_executable(skyroads src/main.c)
target_compile_definitions(skyroads PRIVATE SR_VERSION="${SKYROADS_VERSION}")
target_link_libraries(skyroads PRIVATE srcore skyroads_sdl)
install(TARGETS skyroads RUNTIME DESTINATION .)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../README.md" DESTINATION .)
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
  add_test(NAME launcher COMMAND skyroads --saves test-save --frames 2 --shot launcher.bmp)
  set_tests_properties(launcher PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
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
