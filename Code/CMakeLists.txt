cmake_minimum_required(VERSION 3.21)

project(MXPF
  VERSION 0.1.0
  DESCRIPTION "KvSide cross-platform abstraction library"
  LANGUAGES C CXX
)

if(APPLE)
  enable_language(OBJC OBJCXX)
endif()

include(GNUInstallDirs)

# ------------------------------------------------------------------------------
# Platform detection (order matters: ANDROID and EMSCRIPTEN also set UNIX)
# ------------------------------------------------------------------------------
if(EMSCRIPTEN)
  set(MXPF_PLATFORM website)
elseif(ANDROID)
  set(MXPF_PLATFORM android)
elseif(APPLE)
  set(MXPF_PLATFORM darwin)
elseif(WIN32)
  set(MXPF_PLATFORM windows)
elseif(UNIX)
  set(MXPF_PLATFORM unixlike)
else()
  message(FATAL_ERROR "MXPF: unsupported target system '${CMAKE_SYSTEM_NAME}'")
endif()
string(TOUPPER "${MXPF_PLATFORM}" MXPF_PLATFORM_UPPER)

# ------------------------------------------------------------------------------
# Options
# ------------------------------------------------------------------------------
# Shared libraries make no sense on iOS (static is standard) or Emscripten.
if(EMSCRIPTEN OR IOS)
  set(_mxpf_shared_default OFF)
else()
  set(_mxpf_shared_default ON)
endif()

option(MXPF_BUILD_STATIC   "Build the static library (.a / .lib)"        ON)
option(MXPF_BUILD_SHARED   "Build the shared library (.so/.dylib/.dll)"  ${_mxpf_shared_default})
option(MXPF_BUILD_TESTS    "Build tests"                                 ${PROJECT_IS_TOP_LEVEL})
option(MXPF_BUILD_EXAMPLES "Build examples"                              OFF)

if(NOT MXPF_BUILD_STATIC AND NOT MXPF_BUILD_SHARED)
  message(FATAL_ERROR "MXPF: enable at least one of MXPF_BUILD_STATIC / MXPF_BUILD_SHARED")
endif()

# Static libraries get linked into shared objects (e.g. Android JNI), so use PIC.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ------------------------------------------------------------------------------
# External dependencies (external/)
# ------------------------------------------------------------------------------
# Example:
#   if(EXISTS "${PROJECT_SOURCE_DIR}/external/somelib/CMakeLists.txt")
#     add_subdirectory(external/somelib EXCLUDE_FROM_ALL)
#   endif()

# ------------------------------------------------------------------------------
# Sources: src/core + src/platform/<platform>
# ------------------------------------------------------------------------------
set(_mxpf_platform_dir "${PROJECT_SOURCE_DIR}/src/${MXPF_PLATFORM}")

set(_mxpf_globs
  "${PROJECT_SOURCE_DIR}/src/core/*.cpp"
  "${_mxpf_platform_dir}/*.cpp"
)
if(APPLE)
  list(APPEND _mxpf_globs
    "${PROJECT_SOURCE_DIR}/src/core/*.mm"
    "${_mxpf_platform_dir}/*.mm"
    "${_mxpf_platform_dir}/*.m"
  )
endif()

file(GLOB_RECURSE MXPF_SOURCES CONFIGURE_DEPENDS ${_mxpf_globs})

if(NOT MXPF_SOURCES)
  message(WARNING "MXPF: no sources found yet, using an empty placeholder")
  set(_placeholder "${CMAKE_BINARY_DIR}/mxpf_placeholder.cpp")
  file(WRITE "${_placeholder}" "// MXPF placeholder: add sources under src/\n")
  list(APPEND MXPF_SOURCES "${_placeholder}")
endif()

# ------------------------------------------------------------------------------
# Platform link libraries
# ------------------------------------------------------------------------------
set(MXPF_PLATFORM_LIBS "")
if(MXPF_PLATFORM STREQUAL "android")
  list(APPEND MXPF_PLATFORM_LIBS log android)
elseif(MXPF_PLATFORM STREQUAL "darwin")
  list(APPEND MXPF_PLATFORM_LIBS "-framework Foundation")
elseif(MXPF_PLATFORM STREQUAL "unix")
  find_package(Threads REQUIRED)
  list(APPEND MXPF_PLATFORM_LIBS Threads::Threads ${CMAKE_DL_LIBS})
endif()

# ------------------------------------------------------------------------------
# Shared target configuration
# ------------------------------------------------------------------------------
function(mxpf_configure_target target)
  target_include_directories(${target} PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  )
  target_compile_definitions(${target} PUBLIC MXPF_PLATFORM_${MXPF_PLATFORM_UPPER}=1)

  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()

  if(APPLE)
    target_compile_options(${target} PRIVATE
      $<$<COMPILE_LANGUAGE:OBJC>:-fobjc-arc>
      $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>
    )
  endif()

  if(MXPF_PLATFORM_LIBS)
    target_link_libraries(${target} PUBLIC ${MXPF_PLATFORM_LIBS})
  endif()
endfunction()

# ------------------------------------------------------------------------------
# Library targets: the same sources can produce BOTH a static and a shared lib
# ------------------------------------------------------------------------------
set(_mxpf_installed_targets "")

if(MXPF_BUILD_STATIC)
  add_library(MXPF_static STATIC ${MXPF_SOURCES})
  mxpf_configure_target(MXPF_static)
  # Avoid a clash on Windows: static mxpf.lib vs. the shared library's import lib.
  if(WIN32)
    set_target_properties(MXPF_static PROPERTIES OUTPUT_NAME MXPF_static)
  else()
    set_target_properties(MXPF_static PROPERTIES OUTPUT_NAME MXPF)
  endif()
  add_library(MXPF::static ALIAS MXPF_static)
  list(APPEND _mxpf_installed_targets MXPF_static)
endif()

if(MXPF_BUILD_SHARED)
  add_library(MXPF_shared SHARED ${MXPF_SOURCES})
  mxpf_configure_target(MXPF_shared)
  target_compile_definitions(MXPF_shared PRIVATE MXPF_BUILDING_SHARED=1)
  set_target_properties(MXPF_shared PROPERTIES
    OUTPUT_NAME MXPF
    WINDOWS_EXPORT_ALL_SYMBOLS ON   # temporary: replace with an export header later
  )
  if(NOT ANDROID)
    set_target_properties(MXPF_shared PROPERTIES
      VERSION ${PROJECT_VERSION}
      SOVERSION ${PROJECT_VERSION_MAJOR}
    )
  endif()
  add_library(MXPF::shared ALIAS MXPF_shared)
  list(APPEND _mxpf_installed_targets MXPF_shared)
endif()

# mxpf::mxpf = whatever is available (static preferred)
if(MXPF_BUILD_STATIC)
  add_library(MXPF::MXPF ALIAS MXPF_static)
else()
  add_library(MXPF::MXPF ALIAS MXPF_shared)
endif()

# ------------------------------------------------------------------------------
# Tests / examples
# ------------------------------------------------------------------------------
if(MXPF_BUILD_TESTS)
  enable_testing()
  if(EXISTS "${PROJECT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
  endif()
endif()

if(MXPF_BUILD_EXAMPLES AND EXISTS "${PROJECT_SOURCE_DIR}/examples/CMakeLists.txt")
  add_subdirectory(examples)
endif()

# ------------------------------------------------------------------------------
# Install
# ------------------------------------------------------------------------------
if(PROJECT_IS_TOP_LEVEL)
  install(TARGETS ${_mxpf_installed_targets}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  )
  install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} OPTIONAL)
endif()

message(STATUS "MXPF ${PROJECT_VERSION}: platform=${MXPF_PLATFORM} static=${MXPF_BUILD_STATIC} shared=${MXPF_BUILD_SHARED}")