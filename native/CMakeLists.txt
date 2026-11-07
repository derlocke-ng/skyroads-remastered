cmake_minimum_required(VERSION 3.21)
project(skyroads C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

option(SKYROADS_SYSTEM_SDL "Use an installed SDL3 instead of building it" OFF)
option(SKYROADS_PREFER_STATIC_SDL "With a system SDL3, link SDL3::SDL3-static when available" ON)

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
  include(FetchContent)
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
  src/assets.c
  src/render.c
  src/sim.c
  src/game.c
)
target_include_directories(srcore PUBLIC src)

add_executable(skyroads src/main.c)
target_link_libraries(skyroads PRIVATE srcore skyroads_sdl)

# Headless tools: renderer for regression diffs, data file inspector.
add_executable(dumplevel tools/dumplevel.c)
target_link_libraries(dumplevel PRIVATE srcore)

add_executable(lzsinfo tools/lzsinfo.c)
target_link_libraries(lzsinfo PRIVATE srcore)

# Headless ship simulation: DEMO.REC replay and smoke runs.
add_executable(simtrace tools/simtrace.c)
target_link_libraries(simtrace PRIVATE srcore)

foreach(t srcore skyroads dumplevel lzsinfo simtrace)
  if(MSVC)
    target_compile_options(${t} PRIVATE /W4)
  else()
    target_compile_options(${t} PRIVATE -Wall -Wextra -Wshadow -Wno-unused-parameter)
    target_link_libraries(${t} PRIVATE m)
  endif()
endforeach()
