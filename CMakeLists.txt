#
# Serial Studio
# https://serial-studio.com/
#
# Copyright (C) 2020–2025 Alex Spataru
#
# This file is dual-licensed:
#
# - Under the GNU GPLv3 (or later) for builds that exclude Pro modules.
# - Under the Serial Studio Commercial License for builds that include
#   any Pro functionality.
#
# You must comply with the terms of one of these licenses, depending
# on your use case.
#
# For GPL terms, see <https://www.gnu.org/licenses/gpl-3.0.html>
# For commercial terms, see LICENSES/LicenseRef-SerialStudio-Commercial.txt.
#
# SPDX-License-Identifier: GPL-3.0-or-later OR LicenseRef-SerialStudio-Commercial
#
# Modified for SerialAgent on 2027-01-01

cmake_minimum_required(VERSION 3.20)

#---------------------------------------------------------------------------------------------------
# Project definition and C++ standard
#---------------------------------------------------------------------------------------------------
#
# Sets up the project name and C++ language standard requirements:
# - Project name: Serial-Studio
# - Language: C++ only (no C or other languages)
# - C++ standard: C++20 (required for modern language features)
# - Standard compliance: Strictly required (no compiler extensions fallback)
#
# Qt6 Core and Qml packages are found early to ensure correct CPack calls
# when generating installers and packages later in the build process.
#
#---------------------------------------------------------------------------------------------------

project(Serial-Studio LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
endif()

find_package(
   Qt6 REQUIRED
   COMPONENTS
   Core
   Qml
)

#---------------------------------------------------------------------------------------------------
# Build configuration options
#---------------------------------------------------------------------------------------------------
#
# Available build options and their default values:
#
# Licensing:
#   GPLv3-only edition (BUILD_GPL3=ON): commercial modules are removed and BUILD_COMMERCIAL is unsupported.
#
# Performance:
#   PRODUCTION_OPTIMIZATION=OFF (default) - Set to ON to enable O3, LTO, vectorization
#   ENABLE_PGO=OFF (default)              - Profile-Guided Optimization
#
# Security:
#   ENABLE_HARDENING=OFF (default) - Security hardening flags (FORTIFY, RELRO)
#
# Debugging:
#   DEBUG_SANITIZER=OFF (default) - AddressSanitizer + UBSan for debug builds
#
# Networking:
#   ENABLE_GRPC=OFF (default) - Enable gRPC server on port 8888
#
# Dependencies (zlib, expat, KissFFT, libusb, hidapi) are vendored in lib/ or fetched via
# FetchContent. OpenSSL is fetched as a prebuilt at configure time, and skipped entirely when
# ENABLE_GRPC=ON (gRPC's bundled BoringSSL supplies the crypto). gRPC/protobuf are found via
# find_package when ENABLE_GRPC=ON (install via system package manager).
#
#---------------------------------------------------------------------------------------------------

option(BUILD_GPL3              "Force GPLv3-only build"                 ON)
option(DEBUG_SANITIZER         "Enable sanitizers for debug builds"    OFF)
option(PRODUCTION_OPTIMIZATION "Enable production optimization flags"  OFF)
option(ENABLE_HARDENING        "Enable security hardening flags"       OFF)
option(ENABLE_PGO              "Enable Profile-Guided Optimization"    OFF)
option(ENABLE_GRPC             "Enable gRPC server support"            OFF)
option(SS_USE_MIMALLOC         "Use the mimalloc allocator override"    ON)
option(SS_ALLOC_STATS          "Allocation stats for the hotpath gate" OFF)
option(SS_ENABLE_OPCUA         "Build the OPC UA driver"                ON)
option(SS_ENABLE_EIP           "Build the EtherNet/IP driver"           ON)
option(SS_BUILD_TESTS          "Build the C++ unit-test tier"          OFF)
option(SS_INAPP_TESTS          "Expose the in-app --selftest suites"   OFF)
option(SS_PARSER_ONLY          "Configure only the fuzz targets"       OFF)
option(SS_REQUIRE_ICON_ART     "Require the licensed icon art"         OFF)
option(WITH_WEBENGINE          "Build against Qt WebEngine"             ON)
option(SS_UNITY_BUILD          "Monolithic jumbo build of app sources" OFF)

set(SS_ICON_ART_DIR "" CACHE PATH "Checkout of the private licensed icon art (spec 0116)")
set(SS_UNITY_BATCH_SIZE 8 CACHE STRING
    "Sources per unity TU when SS_UNITY_BUILD=ON (0 = one monolithic TU)")

if(WITH_WEBENGINE)
   add_compile_definitions(SERIAL_STUDIO_WITH_WEBENGINE)
   message(STATUS "WITH_WEBENGINE=ON, building with Qt WebEngine support")
else()
   message(STATUS "WITH_WEBENGINE=OFF, MD viewers will use rich-text and reports will be HTML")
endif()



#---------------------------------------------------------------------------------------------------
# Project metadata and branding
#---------------------------------------------------------------------------------------------------
#
# Configures project metadata used throughout the build system:
#
# Version control:
#   - PROJECT_VERSION_MAJOR: Major version (breaking changes)
#   - PROJECT_VERSION_MINOR: Minor version (new features)
#   - PROJECT_VERSION_PATCH: Patch version (bug fixes)
#   - PROJECT_VERSION: Combined semantic version string
#   - SS_BUILD_COMMIT: Full hash of the commit a CI build was produced from, passed on the
#     configure line (-DSS_BUILD_COMMIT=<sha>). Empty for a local build; nothing here ever
#     invokes git. Shown in the About dialog and pins the assistant's help and source refs.
#
# Branding (varies by BUILD_COMMERCIAL flag):
#   Commercial build:
#     - Display name: "Serial Studio Pro"
#     - Executable: Serial-Studio-Pro (or serial-studio-pro on Linux)
#     - License: Commercial license file
#   GPL build:
#     - Display name: "Serial Studio GPLv3"
#     - Executable: Serial-Studio-GPL3 (or serial-studio-gpl3 on Linux)
#     - License: GPL-3.0-or-later.txt
#
# Other metadata:
#   - PROJECT_VENDOR: Author/copyright holder
#   - PROJECT_CONTACT: Website for support
#   - PROJECT_DESCRIPTION_SUMMARY: Short description for installers
#   - PROJECT_APPCAST: URL for auto-update checks (QSimpleUpdater)
#   - PROJECT_DESCRIPTION_FILE: README for package metadata
#   - PROJECT_FILE_NAME: Base filename for installers/packages
#
# Note: Linux uses lowercase executable names following FHS conventions
#
#---------------------------------------------------------------------------------------------------

set(PROJECT_ROOT_DIR ${CMAKE_CURRENT_LIST_DIR})

set(PROJECT_DISPNAME "SerialAgent")
set(PROJECT_FILE_LICENSE "${PROJECT_ROOT_DIR}/LICENSES/GPL-3.0-or-later.txt")
if (UNIX AND NOT APPLE)
   set(PROJECT_EXECUTABLE "serialagent")
else()
   set(PROJECT_EXECUTABLE "SerialAgent")
endif()

set(PROJECT_VENDOR              "Alex Spataru")
set(PROJECT_CONTACT             "github.com/addiwang/SerialAgent")
set(PROJECT_DESCRIPTION_SUMMARY "Flexible data visualization software for embedded devices and projects")
set(PROJECT_VERSION_MAJOR       "4")
set(PROJECT_VERSION_MINOR       "2")
set(PROJECT_VERSION_PATCH       "4")
set(PROJECT_VERSION             "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}")
set(PROJECT_APPCAST             "")
set(PROJECT_DESCRIPTION_FILE    "${PROJECT_ROOT_DIR}/README.md")
set(PROJECT_FILE_NAME           "${PROJECT_EXECUTABLE}-v${PROJECT_VERSION}")
set(SS_BUILD_COMMIT "" CACHE STRING "Full commit hash of a CI build; empty for local builds")
string(LENGTH "${SS_BUILD_COMMIT}" SS_BUILD_COMMIT_LENGTH)
if(NOT SS_BUILD_COMMIT STREQUAL ""
   AND (NOT SS_BUILD_COMMIT MATCHES "^[0-9a-f]+$"
        OR SS_BUILD_COMMIT_LENGTH LESS 7 OR SS_BUILD_COMMIT_LENGTH GREATER 40))
  message(FATAL_ERROR
    "SS_BUILD_COMMIT must be empty or a lowercase hexadecimal commit hash (7-40 chars); "
    "got '${SS_BUILD_COMMIT}'. It is spliced into help-page URLs and shown in About, so a "
    "branch name or tag here would produce broken references.")
endif()

#---------------------------------------------------------------------------------------------------
# Expose project metadata to source code
#---------------------------------------------------------------------------------------------------
#
# Makes project metadata available as preprocessor definitions in C++ code:
#
# Available macros:
#   - PROJECT_VENDOR: Displayed in About dialog and copyright notices
#   - PROJECT_CONTACT: Used for support links in UI
#   - PROJECT_VERSION: Displayed in title bar, About dialog, logs
#   - PROJECT_COMMIT: Build commit hash from SS_BUILD_COMMIT (empty for local builds)
#   - PROJECT_APPCAST: URL for QSimpleUpdater to check for new versions
#   - PROJECT_DISPNAME: Application display name in UI
#   - PROJECT_DESCRIPTION_SUMMARY: Short description for About/Help
#
# These can be accessed in C++ as string literals:
#   const char *version = PROJECT_VERSION;
#   const char *name = PROJECT_DISPNAME;
#
#---------------------------------------------------------------------------------------------------

add_definitions(-DPROJECT_VENDOR="${PROJECT_VENDOR}")
add_definitions(-DPROJECT_CONTACT="${PROJECT_CONTACT}")
add_definitions(-DPROJECT_VERSION="${PROJECT_VERSION}")
add_definitions(-DPROJECT_COMMIT="${SS_BUILD_COMMIT}")
add_definitions(-DPROJECT_APPCAST="${PROJECT_APPCAST}")
add_definitions(-DPROJECT_DISPNAME="${PROJECT_DISPNAME}")
add_definitions(-DPROJECT_DESCRIPTION_SUMMARY="${PROJECT_DESCRIPTION_SUMMARY}")

#---------------------------------------------------------------------------------------------------
# GPLv3-only license enforcement
#---------------------------------------------------------------------------------------------------

if(DEFINED BUILD_COMMERCIAL AND BUILD_COMMERCIAL)
   message(FATAL_ERROR
      "SerialAgent is GPLv3-only: BUILD_COMMERCIAL is not supported and Pro modules cannot be enabled.")
endif()
unset(BUILD_COMMERCIAL CACHE)
unset(BUILD_COMMERCIAL)
message(STATUS "SerialAgent GPLv3-only build (commercial modules disabled)")

#---------------------------------------------------------------------------------------------------
# System architecture detection
#---------------------------------------------------------------------------------------------------
#
# Logs the target CPU architecture for debugging and optimization reference:
#   - x86_64 / amd64: 64-bit Intel/AMD processors
#   - aarch64: 64-bit ARM processors (Apple Silicon, Raspberry Pi 4+)
#   - armv7l: 32-bit ARM processors (older Raspberry Pi models)
#
# This information is used later to select appropriate optimization flags
# (e.g., -march=x86-64-v2, -march=armv8-a, SSE4.1, NEON)
#
#---------------------------------------------------------------------------------------------------

message(STATUS "CMAKE_SYSTEM_PROCESSOR: ${CMAKE_SYSTEM_PROCESSOR}")

#---------------------------------------------------------------------------------------------------
# Linux toolchain configuration
#---------------------------------------------------------------------------------------------------
#
# Configures archiver and ranlib paths for Linux builds:
#
# Purpose:
#   - Fixes OpenSUSE builds where CMake may not find correct AR/RANLIB paths
#   - Ensures consistent static library creation across distributions
#   - Avoids issues with compiler-specific wrappers (gcc-ar vs ar)
#
# Tools configured:
#   - CMAKE_C_COMPILER_AR: Archive tool for C static libraries
#   - CMAKE_CXX_COMPILER_AR: Archive tool for C++ static libraries
#   - CMAKE_C_COMPILER_RANLIB: Index generator for C static libraries
#   - CMAKE_CXX_COMPILER_RANLIB: Index generator for C++ static libraries
#
# Only applied to Linux (UNIX AND NOT APPLE) to avoid breaking macOS builds
# which use different archiver tools (libtool, ar with different flags)
#
#---------------------------------------------------------------------------------------------------

if (UNIX AND NOT APPLE)
   find_program(SS_AR NAMES ar)
   find_program(SS_RANLIB NAMES ranlib)
   if(SS_AR AND SS_RANLIB)
      set(CMAKE_C_COMPILER_AR "${SS_AR}")
      set(CMAKE_CXX_COMPILER_AR "${SS_AR}")
      set(CMAKE_C_COMPILER_RANLIB "${SS_RANLIB}")
      set(CMAKE_CXX_COMPILER_RANLIB "${SS_RANLIB}")
   else()
      message(WARNING "ar/ranlib not found on PATH; leaving CMake's defaults in place")
   endif()
endif()

#---------------------------------------------------------------------------------------------------
# Compiler warnings configuration
#---------------------------------------------------------------------------------------------------
#
# Per-toolchain warning/conformance switches (one branch runs):
#
#   clang-cl (Windows, MSVC ABI)  /wd4324 /wd4267 + /Zc:inline. The cl.exe-only conformance switches
#                                 /Zc:lambda and /Zc:throwingNew are dropped: clang-cl ignores them
#                                 and warns "argument unused during compilation".
#   MSVC cl.exe (Windows)         /wd4324 (C4324 alignment padding) /wd4267 (C4267 size_t->int) plus
#                                 /Zc:inline /Zc:lambda /Zc:throwingNew conformance switches, and
#                                 /external:anglebrackets /external:W0 so a warning raised inside an
#                                 angle-bracket header (the CRT, Qt's qnumeric.h C4702, lib/) is
#                                 silenced without lowering /W4 on first-party code. Every
#                                 first-party include is quoted, so nothing of ours turns external;
#                                 /external:templates- is deliberately absent (it would surface the
#                                 same Qt template warnings again through our instantiations).
#   GCC/Clang/MinGW               -Wall -Wextra -pedantic, plus -Wshadow (locals shadowing
#                                 members/outers) and -Wundef (undefined macros in #if silently
#                                 evaluating to 0).
#
# Third-party libraries in lib/ build with -w (or /w), so these are effectively app-only.
#
#---------------------------------------------------------------------------------------------------

if(MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  add_compile_options(
    /wd4324
    /wd4267
    /Zc:inline
  )
elseif(MSVC)
  add_compile_options(
    /wd4324
    /wd4267
    /Zc:inline
    /Zc:lambda
    /Zc:throwingNew
    /external:anglebrackets
    /external:W0
  )
else()
  add_compile_options(
    -Wall
    -Wextra
    -pedantic
    -Wshadow
    -Wundef
  )
endif()

#---------------------------------------------------------------------------------------------------
# Build flags: optimization, SIMD, PGO, MiMalloc, sanitizers
#---------------------------------------------------------------------------------------------------
#
# The optimization/SIMD/PGO flags and the ASan/UBSan/TSan sanitizer flags now live in dedicated
# modules under cmake/. include() preserves directory scope, so the directory-level
# add_compile_options/add_link_options apply to every target exactly as the old inline blocks did.
#
#---------------------------------------------------------------------------------------------------

include(${CMAKE_SOURCE_DIR}/cmake/MiMalloc.cmake)
include(${CMAKE_SOURCE_DIR}/cmake/Optimization.cmake)
include(${CMAKE_SOURCE_DIR}/cmake/Sanitizers.cmake)

#---------------------------------------------------------------------------------------------------
# Debug build usability -- disable MSVC checked iterators, -Og elsewhere
#---------------------------------------------------------------------------------------------------
#
# MSVC's debug STL ships with _ITERATOR_DEBUG_LEVEL=2 by default, which wraps every iterator
# operation in a checked iterator. On the FrameReader / FrameBuilder / Dashboard hotpath this
# turns each QMap / std::map / std::vector access into a bounds-checked tree walk and drops
# throughput by an order of magnitude under Debug. Disabling the checks restores usable Debug
# performance while leaving Q_ASSERT, debug symbols, and stepping intact.
#
# ABI consequence: every translation unit (including lib/) must agree on the iterator macros,
# so these are project-wide compile definitions rather than per-target.
#
# On GCC/Clang/AppleClang the equivalent usability problem is plain -O0: the acquisition hotpath
# and plot-envelope kernels run an order of magnitude slower and the dashboard cannot keep up
# with live data. -Og (debug-friendly optimization; -O1 on Clang) restores usable throughput
# while keeping assertions, symbols, and stepping. Debug carries no LTO/dead-strip, so the Lua
# unwind guarantees are unaffected, and no math or -march flags change here.
#---------------------------------------------------------------------------------------------------

if(MSVC)
   add_compile_definitions(
      $<$<CONFIG:Debug>:_ITERATOR_DEBUG_LEVEL=0>
      $<$<CONFIG:Debug>:_HAS_ITERATOR_DEBUGGING=0>
   )
else()
   add_compile_options($<$<CONFIG:Debug>:-Og>)
endif()

#---------------------------------------------------------------------------------------------------
# Build flags: security hardening and code signing
#---------------------------------------------------------------------------------------------------
#
# Hardening.cmake carries the directory-level ENABLE_HARDENING block (unchanged) plus the
# per-target serial_studio_harden() deltas. Signing.cmake defines serial_studio_sign(). Both are
# called on the executable in app/CMakeLists.txt. Must be included before add_subdirectory().
#
#---------------------------------------------------------------------------------------------------

include(${CMAKE_SOURCE_DIR}/cmake/Hardening.cmake)
include(${CMAKE_SOURCE_DIR}/cmake/Signing.cmake)

#---------------------------------------------------------------------------------------------------
# Subdirectory build order
#---------------------------------------------------------------------------------------------------
#
# Builds project components in dependency order:
#
# 1. lib/ (third-party libraries and dependencies):
#    - KissFFT: Fast Fourier Transform library for FFT plots
#    - QCodeEditor: Syntax-highlighted code editor for JSON/JS
#    - QSimpleUpdater: Auto-update framework
#    - mdflib: MDF4/MF4 file format parser
#    - OpenSSL: Prebuilt, linked only when ENABLE_GRPC=OFF (the distro's copy on Linux)
#    - ZLIB: Compression library (FetchContent or system)
#    - EXPAT: XML parser (FetchContent or system)
#
# 2. app/ (main application):
#    - Serial Studio executable (links against lib/ targets)
#    - QML UI files and resources
#    - Platform-specific deployment (Windows RC, macOS plist, Linux desktop)
#
# Note: lib/ must be built first because app/ depends on its targets
#
#---------------------------------------------------------------------------------------------------

if(SS_PARSER_ONLY)
  set(SS_BUILD_TESTS ON CACHE BOOL "Build the C++ unit-test tier" FORCE)
endif()

if(SS_BUILD_TESTS)
  enable_testing()
endif()

add_subdirectory(lib)
add_subdirectory(app)

#---------------------------------------------------------------------------------------------------
# Build configuration summary
#---------------------------------------------------------------------------------------------------
#
# Logs active compiler flags for debugging and verification:
#
# LIB Compile Options:
#   - Shows flags applied to third-party libraries (lib/ subdirectory)
#   - Typically includes: -w (suppress warnings), -fvisibility=hidden
#
# APP Compile Options:
#   - Shows flags applied to main application (app/ subdirectory)
#   - Includes: optimization flags, warnings, sanitizers, hardening, etc.
#
# This output helps verify that:
#   - Optimization flags are correctly applied
#   - Security hardening is enabled (if requested)
#   - Platform-specific flags are set appropriately
#   - LTO and PGO are active (if enabled)
#
# Check CMake output during configuration to see these flags
#
#---------------------------------------------------------------------------------------------------

get_directory_property(SUBDIRECTORY_COMPILE_OPTIONS DIRECTORY lib COMPILE_OPTIONS)
message(STATUS "LIB Compile Options: ${SUBDIRECTORY_COMPILE_OPTIONS}")

get_directory_property(SUBDIRECTORY_COMPILE_OPTIONS DIRECTORY app COMPILE_OPTIONS)
message(STATUS "APP Compile Options: ${SUBDIRECTORY_COMPILE_OPTIONS}")
