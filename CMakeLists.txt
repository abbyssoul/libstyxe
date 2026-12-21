cmake_minimum_required(VERSION 3.15)
project(styxe DESCRIPTION "Sans-I/O 9P2000 parser and writer" LANGUAGES CXX)

option(COVERAGE "Generate coverage data" OFF)
option(SANITIZE "Enable sanitizers" OFF)
option(PROFILE "Enable profile information" OFF)

include(CTest)
include(GNUInstallDirs)
include(cmake/compile_flags.cmake)
find_package(libsolace CONFIG REQUIRED)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

add_subdirectory(src)
if(BUILD_TESTING)
    find_package(GTest CONFIG REQUIRED)
    add_subdirectory(test)
endif()
add_subdirectory(examples EXCLUDE_FROM_ALL)

configure_file(libstyxe.pc.in libstyxe.pc @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/libstyxe.pc" DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
