set(TEST_SOURCE_FILES
        main_gtest.cpp
        ci/teamcity_messages.cpp
        ci/teamcity_gtest.cpp
        testHarnes.cpp

        test_messageParser.cpp
        test_conformance.cpp
        test_wireFrames.cpp

        test_9P2000.cpp
        test_9P2000e.cpp
        test_9P2000u.cpp
        test_9P2000L.cpp

        test_9PDirListingWriter.cpp
        test_9P2000L_dirReader.cpp
    )

find_package(GTest REQUIRED)

add_executable(test_${PROJECT_NAME} EXCLUDE_FROM_ALL ${TEST_SOURCE_FILES})
target_link_libraries(test_${PROJECT_NAME} PRIVATE ${PROJECT_NAME} GTest::gtest)

# Windows has no RPATH: put the library DLL next to the test so the loader finds it.
# A missing DLL raises a "DLL not found" system dialog, which blocks forever on a CI runner.
get_target_property(LIBRARY_TYPE ${PROJECT_NAME} TYPE)
if (WIN32 AND LIBRARY_TYPE STREQUAL "SHARED_LIBRARY")
  add_custom_command(TARGET test_${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_FILE:${PROJECT_NAME}> $<TARGET_FILE_DIR:test_${PROJECT_NAME}>)
endif()

add_test(
    NAME test_${PROJECT_NAME}
    COMMAND test_${PROJECT_NAME}
    )
