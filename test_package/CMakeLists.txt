cmake_minimum_required(VERSION 3.15)
project(PackageTest LANGUAGES CXX)

find_package(libstyxe CONFIG REQUIRED)
add_executable(example example.cpp)
target_compile_features(example PRIVATE cxx_std_17)
target_link_libraries(example PRIVATE libstyxe::libstyxe)
