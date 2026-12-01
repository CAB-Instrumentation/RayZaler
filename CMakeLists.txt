cmake_minimum_required(VERSION 3.20.0)

set(RAYZER_VERSION 0.1)

# Define the project
project(
  RayZaler
  VERSION ${RAYZER_VERSION}
  LANGUAGES CXX)

# C++17 for every target (std::variant and others). GCC defaults to it,
# but Apple clang does not, so it must be requested explicitly.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake/modules")

if(APPLE)
  # Search frameworks after the standard and Homebrew prefixes: some
  # frameworks bundle old copies of common headers (Mono ships libpng 1.4's
  # png.h), which made the build mix them with Homebrew's libpng 1.6 and crash.
  # Also ignore XQuartz's prefixes: old libpng and an OSMesa that does not
  # match Apple's OpenGL.
  set(CMAKE_FIND_FRAMEWORK LAST)
  list(APPEND CMAKE_IGNORE_PREFIX_PATH /usr/X11R6 /usr/X11 /opt/X11)
endif()

option(RZ_WITH_OSMESA  "Off-screen rendering (export view to image) with OSMesa, if found" ON)
option(RZ_BUILD_VIEWER "Build RZViewer (needs GLUT), if GLUT is found" ON)

find_package(PNG++ REQUIRED)

if(WIN32)
  message(STATUS "Getting SWIG: ...")
  include(swig)
  message(STATUS "Getting SWIG: ...DONE")
endif()

include(python)

# The library code is in src
add_subdirectory(lib/Catch2)
add_subdirectory(LibRZ)
add_subdirectory(LibRZTests)
if(RZ_BUILD_VIEWER)
  find_package(GLUT QUIET)
  if(GLUT_FOUND)
    add_subdirectory(RZViewer)
  else()
    message(WARNING "GLUT not found: RZViewer will not be built")
  endif()
endif()
add_subdirectory(RZGUI)
