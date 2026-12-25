cmake_minimum_required(VERSION 3.24)
cmake_policy(SET CMP0091 NEW)
project(AshenVeil VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # no redistributable needed to play

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

option(ASHEN_DEV_TOOLS "Compile the in-game developer overlay and test harness" ON)

# Bundled SDL3 development packages (Windows / MSVC). Other platforms use the system packages.
file(GLOB ASHEN_SDL_DIRS "${CMAKE_SOURCE_DIR}/third_party/SDL3*")
list(APPEND CMAKE_PREFIX_PATH ${ASHEN_SDL_DIRS})
find_package(SDL3 REQUIRED CONFIG)
find_package(SDL3_image REQUIRED CONFIG)
find_package(SDL3_ttf REQUIRED CONFIG)
find_package(SDL3_mixer REQUIRED CONFIG)

if(MSVC)
  add_compile_options(/W4 /permissive- /utf-8 /MP /wd4244 /wd4267 /wd4305 /wd4100)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
  add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

# --- Simulation library: no rendering, shared by the game and the offline tools ----------------
file(GLOB CORE_SRC CONFIGURE_DEPENDS src/core/*.cpp src/physics/*.cpp)
add_library(ashen_core STATIC ${CORE_SRC})
target_include_directories(ashen_core PUBLIC src)

# --- Game --------------------------------------------------------------------------------------
file(GLOB_RECURSE GAME_SRC CONFIGURE_DEPENDS src/*.cpp)
list(FILTER GAME_SRC EXCLUDE REGEX "/src/(core|physics)/")
add_executable(AshenVeil ${GAME_SRC})
if(WIN32)
  enable_language(RC)
  target_sources(AshenVeil PRIVATE res/ashenveil.rc)
endif()
target_link_libraries(AshenVeil PRIVATE ashen_core SDL3::SDL3 SDL3_image::SDL3_image SDL3_ttf::SDL3_ttf SDL3_mixer::SDL3_mixer)
if(ASHEN_DEV_TOOLS)
  target_compile_definitions(AshenVeil PRIVATE ASHEN_DEV=1)
endif()
if(MSVC)
  set_target_properties(AshenVeil PROPERTIES WIN32_EXECUTABLE ON)
endif()

# --- Offline content tools ----------------------------------------------------------------------
file(GLOB WORLDGEN_SRC CONFIGURE_DEPENDS tools/worldgen/*.cpp)
if(WORLDGEN_SRC)
  add_executable(worldgen ${WORLDGEN_SRC})
  target_link_libraries(worldgen PRIVATE ashen_core)
endif()
file(GLOB ASSETGEN_SRC CONFIGURE_DEPENDS tools/assetgen/*.cpp)
if(ASSETGEN_SRC)
  add_executable(assetgen ${ASSETGEN_SRC})
  target_link_libraries(assetgen PRIVATE ashen_core SDL3::SDL3 SDL3_image::SDL3_image)
endif()

# --- Runtime files next to the executable --------------------------------------------------------
if(WIN32)
  add_custom_command(TARGET AshenVeil POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:AshenVeil> $<TARGET_FILE_DIR:AshenVeil>
    COMMAND_EXPAND_LISTS)
endif()

# "cmake --install build --prefix dist" produces a self-contained folder to ship.
install(TARGETS AshenVeil RUNTIME DESTINATION .)
if(WIN32)
  install(FILES $<TARGET_RUNTIME_DLLS:AshenVeil> DESTINATION .)
endif()
install(DIRECTORY assets DESTINATION .)
install(FILES README.md DESTINATION .)
