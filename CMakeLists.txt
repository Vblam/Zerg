cmake_minimum_required(VERSION 3.24)
cmake_policy(SET CMP0091 NEW)
cmake_policy(SET CMP0141 NEW)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" ZERG_VERSION LIMIT_COUNT 1)
string(STRIP "${ZERG_VERSION}" ZERG_VERSION)

project(Zerg VERSION ${ZERG_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
foreach(CFG Release Debug RelWithDebInfo MinSizeRel)
  string(TOUPPER "${CFG}" CFG_UPPER)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CFG_UPPER} "${CMAKE_BINARY_DIR}/bin")
endforeach()

set(CEF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/cef" CACHE PATH "Path to CEF binary distribution")
set(CEF_WRAPPER_LIB "" CACHE FILEPATH "Optional prebuilt libcef_dll_wrapper.lib for fast CI builds")

if(NOT EXISTS "${CEF_ROOT}/include/cef_app.h")
  message(FATAL_ERROR "CEF_ROOT (${CEF_ROOT}) does not contain include/cef_app.h.")
endif()

configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/src/version.h.in"
  "${CMAKE_CURRENT_BINARY_DIR}/generated/version.h"
  @ONLY
)

if(CEF_WRAPPER_LIB AND EXISTS "${CEF_WRAPPER_LIB}")
  add_library(libcef_dll_wrapper STATIC IMPORTED)
  set_target_properties(libcef_dll_wrapper PROPERTIES
    IMPORTED_LOCATION "${CEF_WRAPPER_LIB}"
  )
else()
  set(USE_SANDBOX OFF CACHE BOOL "" FORCE)
  set(CEF_RUNTIME_LIBRARY_FLAG "/MT" CACHE STRING "" FORCE)
  list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
  find_package(CEF REQUIRED)
  add_subdirectory("${CEF_ROOT}/libcef_dll" libcef_dll_wrapper_build)
endif()

set(ZERG_SOURCES
  src/main.cpp
  src/app/browser_app.h
  src/app/browser_app.cpp
  src/core/paths.h
  src/core/settings.h
  src/core/settings.cpp
  src/core/history.h
  src/core/history.cpp
  src/core/bookmarks.h
  src/core/bookmarks.cpp
  src/core/downloads.h
  src/core/downloads.cpp
  src/core/updater.h
  src/core/updater.cpp
  src/core/stats.h
  src/core/stats.cpp
  src/core/adblock.h
  src/core/adblock.cpp
  src/core/tiles.h
  src/core/tiles.cpp
  src/core/content_scripts.h
  src/core/content_scripts.cpp
  src/core/multistream_server.h
  src/core/multistream_server.cpp
  src/cef/browser_client.h
  src/cef/browser_client.cpp
  src/cef/zerg_scheme.h
  src/cef/zerg_scheme.cpp
  src/ui/theme.h
  src/ui/chrome_renderer.h
  src/ui/chrome_renderer.cpp
  src/ui/main_window.h
  src/ui/main_window.cpp
)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/zerg.ico")
  list(APPEND ZERG_SOURCES resources/zerg.rc)
endif()

add_executable(Zerg WIN32 ${ZERG_SOURCES})

target_include_directories(Zerg PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${CMAKE_CURRENT_SOURCE_DIR}/resources"
  "${CMAKE_CURRENT_BINARY_DIR}/generated"
  "${CEF_ROOT}"
)

target_compile_definitions(Zerg PRIVATE
  UNICODE
  _UNICODE
  WIN32_LEAN_AND_MEAN
  NOMINMAX
  WRAPPING_CEF_SHARED
)

if(MSVC)
  target_compile_options(Zerg PRIVATE
    /W4
    /utf-8
    /permissive-
    /Zc:__cplusplus
    /MP
    /wd4100
  )
  set_target_properties(Zerg PROPERTIES
    LINK_FLAGS "/MANIFEST:NO"
  )
  add_custom_command(TARGET Zerg POST_BUILD
    COMMAND mt.exe -nologo
      -manifest "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.manifest"
      "-outputresource:$<TARGET_FILE:Zerg>;#1"
    COMMENT "Embedding Per-Monitor V2 DPI manifest"
  )
endif()

set(CEF_LIB_DIR "${CEF_ROOT}/Release")
if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND EXISTS "${CEF_ROOT}/Debug/libcef.lib")
  set(CEF_LIB_DIR "${CEF_ROOT}/Debug")
endif()

target_link_libraries(Zerg PRIVATE
  "${CEF_LIB_DIR}/libcef.lib"
  libcef_dll_wrapper
  d2d1.lib
  dwrite.lib
  dwmapi.lib
  uxtheme.lib
  comctl32.lib
  shlwapi.lib
  shell32.lib
  ole32.lib
  user32.lib
  gdi32.lib
  winhttp.lib
  ws2_32.lib
  psapi.lib
)

add_custom_command(TARGET Zerg POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CEF_LIB_DIR}" "$<TARGET_FILE_DIR:Zerg>"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CEF_ROOT}/Resources" "$<TARGET_FILE_DIR:Zerg>"
  COMMAND ${CMAKE_COMMAND} -E remove -f
    "$<TARGET_FILE_DIR:Zerg>/libcef.lib"
    "$<TARGET_FILE_DIR:Zerg>/cef_sandbox.lib"
  COMMENT "Staging CEF runtime binaries and resources into build/bin"
)
