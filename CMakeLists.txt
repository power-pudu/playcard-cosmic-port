cmake_minimum_required(VERSION 3.24)
project(CosmicPort VERSION 1.0.0 LANGUAGES C CXX)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(COSMIC_VENDOR_SDL   "Fetch and build SDL3 from source instead of using a system package" ON)
option(COSMIC_BUILD_TOOLS  "Build the cosmic-extract asset tool" ON)
option(COSMIC_STATIC_SDL   "Link SDL3 statically (vendored build only)" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---------------------------------------------------------------------------
# SDL3
# ---------------------------------------------------------------------------
if(COSMIC_VENDOR_SDL)
  include(FetchContent)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_TESTS OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  if(COSMIC_STATIC_SDL)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
  endif()
  FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG        release-3.4.16
    GIT_SHALLOW    TRUE
    EXCLUDE_FROM_ALL)
  FetchContent_MakeAvailable(SDL3)
else()
  find_package(SDL3 REQUIRED CONFIG)
endif()

# ---------------------------------------------------------------------------
# Warnings
# ---------------------------------------------------------------------------
add_library(cosmic_warnings INTERFACE)
if(MINGW)
  # Self-contained .exe: no libstdc++/libc++/libunwind DLLs to ship.
  target_link_options(cosmic_warnings INTERFACE -static)
endif()
if(MSVC)
  target_compile_options(cosmic_warnings INTERFACE /W4 /permissive- /utf-8)
else()
  target_compile_options(cosmic_warnings INTERFACE -Wall -Wextra -Wno-unused-parameter)
endif()

# ---------------------------------------------------------------------------
# Platform-independent asset library (no SDL dependency; shared with tools)
# ---------------------------------------------------------------------------
add_library(cosmic_assets STATIC
  src/assets/PeResources.cpp
  src/assets/Dib.cpp
  src/assets/Wav.cpp
  src/assets/Avi.cpp
  src/assets/Cinepak.cpp
  src/assets/Iso9660.cpp
  src/assets/PngWriter.cpp)
target_include_directories(cosmic_assets PUBLIC src)
target_link_libraries(cosmic_assets PRIVATE cosmic_warnings)

# ---------------------------------------------------------------------------
# Game executable
# ---------------------------------------------------------------------------
add_executable(cosmic
  src/main.cpp
  src/core/Engine.cpp
  src/core/Config.cpp
  src/core/Log.cpp
  src/core/Paths.cpp
  src/assets/AssetManager.cpp
  src/render/Renderer.cpp
  src/audio/Mixer.cpp
  src/input/Input.cpp
  src/ui/SettingsMenu.cpp
  src/game/Game.cpp
  src/game/Map.cpp
  src/game/Combat.cpp
  src/game/Boss.cpp
  src/game/World.cpp
  src/game/HiScore.cpp)
target_link_libraries(cosmic PRIVATE cosmic_assets SDL3::SDL3 cosmic_warnings)
if(WIN32)
  set_target_properties(cosmic PROPERTIES WIN32_EXECUTABLE ON)
endif()
if(APPLE)
  set_target_properties(cosmic PROPERTIES MACOSX_BUNDLE ON
    MACOSX_BUNDLE_BUNDLE_NAME "Cosmic"
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.cosmicport.cosmic")
endif()

if(COSMIC_BUILD_TOOLS)
  add_executable(cosmic-extract tools/cosmic_extract.cpp)
  target_link_libraries(cosmic-extract PRIVATE cosmic_assets cosmic_warnings)
endif()

install(TARGETS cosmic RUNTIME DESTINATION . BUNDLE DESTINATION .)
