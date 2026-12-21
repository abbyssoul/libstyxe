set(SOURCE_FILES
    encoder.cpp
    decoder.cpp
    errorDomain.cpp

    9p2000_writer.cpp
    9p2000.cpp
    9p2000e.cpp
    9p2000u.cpp
    9p2000L.cpp
    messageWriter.cpp
    messageParser.cpp
    )

add_library(${PROJECT_NAME} ${SOURCE_FILES})
target_compile_features(styxe PUBLIC cxx_std_17)
target_include_directories(styxe PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(styxe PUBLIC libsolace::libsolace)

install(TARGETS ${PROJECT_NAME}
        PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
