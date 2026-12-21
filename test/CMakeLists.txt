set(TEST_SOURCE_FILES
        main_gtest.cpp
        ci/teamcity_messages.cpp
        ci/teamcity_gtest.cpp
        testHarnes.cpp

        test_messageParser.cpp
        test_conformance.cpp

        test_9P2000.cpp
        test_9P2000e.cpp
        test_9P2000u.cpp
        test_9P2000L.cpp

        test_9PDirListingWriter.cpp
        test_9P2000L_dirReader.cpp
    )


add_executable(test_styxe ${TEST_SOURCE_FILES})
target_link_libraries(test_styxe PRIVATE styxe GTest::gtest)
add_test(NAME test_styxe COMMAND test_styxe)
