# Build examples

# 9P message decode example
add_executable(9pdecode EXCLUDE_FROM_ALL 9pdecode.cpp)
target_link_libraries(9pdecode ${PROJECT_NAME})

# 9P message corpus generator for fuzzer
add_executable(9p-corpus EXCLUDE_FROM_ALL 9p-corpus.cpp)
target_link_libraries(9p-corpus ${PROJECT_NAME})

# 9P message parser fuzzer
add_executable(9p-fuzz-parser EXCLUDE_FROM_ALL 9p-fuzz-parser.cpp)
target_link_libraries(9p-fuzz-parser ${PROJECT_NAME})
if (STYXE_FUZZING)
    target_compile_definitions(9p-fuzz-parser PRIVATE STYXE_LIBFUZZER)
    target_link_options(9p-fuzz-parser PRIVATE -fsanitize=fuzzer)
endif()

add_custom_target(examples
    DEPENDS 9pdecode 9p-corpus 9p-fuzz-parser)
