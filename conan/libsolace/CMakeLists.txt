cmake_minimum_required(VERSION 3.15)
project(solace LANGUAGES CXX)
include(GNUInstallDirs)

# Reuse the upstream source list and install rules, bypassing conan_basic_setup().
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_subdirectory(upstream/src)
target_compile_features(solace PUBLIC cxx_std_17)
target_include_directories(solace PUBLIC upstream/include)
install(DIRECTORY upstream/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
