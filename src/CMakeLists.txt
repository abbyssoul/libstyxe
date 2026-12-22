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
target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_17)
target_include_directories(${PROJECT_NAME} PUBLIC
    $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
# Private headers shared between library sources (not installed).
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(${PROJECT_NAME} PUBLIC libsolace::libsolace)

set_target_properties(${PROJECT_NAME} PROPERTIES EXPORT_NAME libstyxe)
install(TARGETS ${PROJECT_NAME} EXPORT libstyxeTargets
        PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})

set(config_dir "${CMAKE_INSTALL_LIBDIR}/cmake/libstyxe")
install(EXPORT libstyxeTargets NAMESPACE libstyxe:: DESTINATION "${config_dir}")
install(FILES "${PROJECT_SOURCE_DIR}/cmake/libstyxeConfig.cmake" DESTINATION "${config_dir}")
