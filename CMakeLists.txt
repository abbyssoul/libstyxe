cmake_minimum_required(VERSION 3.15)
project(styxe
  DESCRIPTION "Sans-I/O 9P2000 parser and writer"
  LANGUAGES CXX
)

set(PROJECT_DESCRIPTION "Sans-I/O 9P2000 parser and writer")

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
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# Install pkgconfig descriptor
if (PKG_CONFIG)
  if (NOT STYXE_VERSION)
    set(STYXE_VERSION "${PROJECT_VERSION}")
  endif()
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
