cmake_minimum_required(VERSION 3.18)
project(Zachetka VERSION 1.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CTest)
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)
find_package(OpenSSL 1.1.1 REQUIRED COMPONENTS Crypto)
find_path(QRENCODE_INCLUDE_DIR qrencode.h REQUIRED)
find_library(QRENCODE_LIBRARY qrencode REQUIRED)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(journal OBJECT
    app/application.cpp
    app/window.cpp
    app/auth.cpp
    app/share.cpp
    app/student.cpp
    app/binary_file.cpp
    app/operations.cpp
)
target_include_directories(journal PUBLIC app PRIVATE ${QRENCODE_INCLUDE_DIR})
target_link_libraries(journal PUBLIC Qt6::Widgets OpenSSL::Crypto ${QRENCODE_LIBRARY})
qt_add_resources(journal "branding"
    PREFIX "/"
    FILES resources/avtf.png resources/faculty.png
)
add_executable(session_quality WIN32 MACOSX_BUNDLE app/main.cpp)
target_link_libraries(session_quality PRIVATE journal)
install(TARGETS session_quality RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} BUNDLE DESTINATION .)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    configure_file(session-quality.desktop.in session-quality.desktop @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/session-quality.desktop"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
endif()

if(BUILD_TESTING)
    add_executable(journal_tests tests/journal.cpp)
    target_link_libraries(journal_tests PRIVATE journal)
    add_test(NAME journal COMMAND journal_tests)
    add_executable(window_tests tests/window.cpp)
    target_link_libraries(window_tests PRIVATE journal)
    add_test(NAME window COMMAND window_tests)
    set_tests_properties(window PROPERTIES TIMEOUT 30)
endif()
