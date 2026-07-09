cmake_minimum_required(VERSION 3.16)

project(runspace-qt-debian VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_AUTOUIC_SEARCH_PATHS
    ${CMAKE_CURRENT_SOURCE_DIR}/ui
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Network LinguistTools)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network LinguistTools)
find_package(OpenSSL REQUIRED)

set(TS_FILES
    runspace-qt-debian_en_AS.ts
)

set(PROJECT_SOURCES
    src/main.cpp
    src/mainwindow.cpp
    src/apiclient.cpp
    src/chatwindow.cpp
    src/chatwindow_e2ee.cpp
    src/chatwindow_messages.cpp
    src/newconversationdialog.cpp

    include/mainwindow.h
    include/apiclient.h
    include/chatwindow.h
    include/newconversationdialog.h

    ui/mainwindow.ui
    ui/chatwindow.ui

    ${TS_FILES}
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(runspace-qt-debian
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )

    qt_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
else()
    if(ANDROID)
        add_library(runspace-qt-debian SHARED
            ${PROJECT_SOURCES}
        )
    else()
        add_executable(runspace-qt-debian
            ${PROJECT_SOURCES}
        )
    endif()

    qt5_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
endif()

target_include_directories(runspace-qt-debian PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

set_target_properties(runspace-qt-debian PROPERTIES OUTPUT_NAME runspace-linux-lite)

target_link_libraries(runspace-qt-debian PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Network
    OpenSSL::Crypto
)

if(${QT_VERSION} VERSION_LESS 6.1.0)
    set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.runspace.linuxlite)
endif()

set_target_properties(runspace-qt-debian PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)

install(FILES packaging/runspace-linux-lite.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

install(TARGETS runspace-qt-debian
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(runspace-qt-debian)
endif()


set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "runspace-linux-lite")
set(CPACK_PACKAGE_VENDOR "RunSpace")
set(CPACK_PACKAGE_CONTACT "support@runspace.cloud")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Lightweight Linux desktop client for RunSpace.cloud")
set(CPACK_PACKAGE_VERSION "0.1.1")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "RunSpace")
set(CPACK_DEBIAN_PACKAGE_SECTION "net")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)

include(CPack)
