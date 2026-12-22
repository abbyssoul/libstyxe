cmake_minimum_required(VERSION 3.15)
# Explicit toolchain/release versions take precedence over the checkout and archive fallback.
set(version_header "${CMAKE_CURRENT_SOURCE_DIR}/include/styxe/version.hpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${version_header}")
file(READ "${version_header}" version_text)
if(NOT STYXE_VERSION AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
  execute_process(COMMAND git describe --tags WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                  OUTPUT_VARIABLE STYXE_VERSION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
  string(REGEX REPLACE "^v" "" STYXE_VERSION "${STYXE_VERSION}")
  string(REGEX REPLACE "-([0-9]+)-g([0-9a-f]+)$" "-\\1.g\\2" STYXE_VERSION "${STYXE_VERSION}")
endif()
if(NOT STYXE_VERSION)
  string(REGEX MATCH "#define STYXE_VERSION_STRING \"([^\"]+)\"" fallback "${version_text}")
  set(STYXE_VERSION "${CMAKE_MATCH_1}")
endif()
string(REGEX MATCH "^[0-9]+[.][0-9]+[.][0-9]+" STYXE_CORE_VERSION "${STYXE_VERSION}")
if(NOT STYXE_CORE_VERSION)
  message(FATAL_ERROR "Invalid STYXE_VERSION: ${STYXE_VERSION}")
endif()

project(styxe VERSION "${STYXE_CORE_VERSION}"
  DESCRIPTION "Sans-I/O 9P2000 parser and writer"
  LANGUAGES CXX
)

# Use the same public header for the library, build-tree consumers and installed consumers.
set(PROJECT_VERSION_BUILD "${PROJECT_VERSION_PATCH}")
foreach(field MAJOR MINOR BUILD)
  string(REGEX REPLACE "#define STYXE_VERSION_${field} [0-9]+"
         "#define STYXE_VERSION_${field} ${PROJECT_VERSION_${field}}" version_text "${version_text}")
endforeach()
string(REGEX REPLACE "#define STYXE_VERSION_STRING \"[^\"]+\""
       "#define STYXE_VERSION_STRING \"${STYXE_VERSION}\"" version_text "${version_text}")
set(generated_version "${CMAKE_CURRENT_BINARY_DIR}/include/styxe/version.hpp")
file(GENERATE OUTPUT "${generated_version}" CONTENT "${version_text}")

option(COVERAGE "Generate coverage data" OFF)
option(SANITIZE "Enable 'sanitize' compiler flag" OFF)
option(PROFILE "Enable profile information" OFF)
option(PKG_CONFIG "Enable installation of pkgconfig file" ON)
option(STYXE_BUILD_TESTS "Build unit tests (requires GTest)" ON)
option(STYXE_BUILD_EXAMPLES "Build examples" ON)
option(STYXE_FUZZING "Build the parser harness with Clang libFuzzer" OFF)

# A shared library on Windows exports every symbol: the sources carry no export annotations.
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

include(GNUInstallDirs)
include(cmake/compile_flags.cmake)
find_package(libsolace CONFIG REQUIRED)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

if (STYXE_FUZZING)
    if (NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "STYXE_FUZZING requires Clang and libFuzzer")
    endif()
    # Instrument the codec as well as the entry point. Only the harness uses libFuzzer's main.
    add_compile_options(-O1 -g -fno-omit-frame-pointer -fsanitize=fuzzer-no-link,address,undefined
                        -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

# ---------------------------------
# Build project dependencies
# ---------------------------------
add_subdirectory(src)

# Test and example targets are EXCLUDE_FROM_ALL themselves. Their directories must not be: the Visual Studio
# generator leaves targets of an EXCLUDE_FROM_ALL directory out of the top-level solution, so
# `cmake --build --target test_styxe` can not find them.
if (STYXE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(test)
endif()

if (STYXE_BUILD_EXAMPLES OR STYXE_FUZZING)
  add_subdirectory(examples)
endif()

# Install include headers
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} PATTERN "version.hpp" EXCLUDE)
install(FILES "${generated_version}" DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/styxe)

# Install pkgconfig descriptor
if (PKG_CONFIG)
  file(RELATIVE_PATH STYXE_PREFIX_RELATIVE "${CMAKE_INSTALL_FULL_LIBDIR}/pkgconfig" "${CMAKE_INSTALL_PREFIX}")
  configure_file(lib${PROJECT_NAME}.pc.in lib${PROJECT_NAME}.pc @ONLY)
  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/lib${PROJECT_NAME}.pc
      DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
endif()

# ---------------------------------
# Show build configuration status:
# ---------------------------------
message(STATUS "BUILD_TYPE: ${CMAKE_BUILD_TYPE}")
message(STATUS "CXXFLAGS: ${CMAKE_CXX_FLAGS}")
message(STATUS "SANITIZE: ${SANITIZE}")
message(STATUS "COVERAGE: ${COVERAGE}")
