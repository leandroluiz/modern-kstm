# SPDX-FileCopyrightText: 2026 KSTM Modern contributors
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.24)

project(kstm-modern VERSION 1.0.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(KSTM_APP_ID "io.github.kstm.Kstm" CACHE STRING "Reverse-DNS application id")
option(KSTM_BUILD_TESTS "Build unit tests" ${BUILD_TESTING})
option(KSTM_BUILD_INTEGRATION_TESTS "Build tests that require a local sshd and ssh-keygen" OFF)

add_compile_definitions(
    KSTM_APP_ID="${KSTM_APP_ID}"
    TRANSLATION_DOMAIN="kstm"
    KSTM_VERSION="${PROJECT_VERSION}"
)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network Widgets Test)
find_package(KF6Config REQUIRED)
find_package(KF6CoreAddons REQUIRED)
find_package(KF6DBusAddons REQUIRED)
find_package(KF6I18n REQUIRED)
find_package(KF6Notifications REQUIRED)
find_package(KF6StatusNotifierItem REQUIRED)
find_package(KF6WidgetsAddons REQUIRED)

add_library(kstm-core STATIC
    src/domain/tunnel.h
    src/domain/tunnel.cpp
    src/domain/profile.h
    src/domain/validation.h
    src/domain/validation.cpp
    src/domain/connectionstate.h
    src/ssh/commandbuilder.h
    src/ssh/commandbuilder.cpp
    src/config/profilestore.h
    src/config/profilestore.cpp
    src/config/legacyimporter.h
    src/config/legacyimporter.cpp
    src/ssh/process.h
    src/ssh/process.cpp
    src/ssh/qprocesssshprocess.h
    src/ssh/qprocesssshprocess.cpp
    src/ssh/scheduler.h
    src/ssh/scheduler.cpp
    src/ssh/connectioncontroller.h
    src/ssh/connectioncontroller.cpp
    src/ssh/profilemanager.h
    src/ssh/profilemanager.cpp
    src/app/autostart.h
    src/app/autostart.cpp
)
target_include_directories(kstm-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kstm-core PUBLIC Qt6::Core Qt6::Network)
target_compile_options(kstm-core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)

add_library(kstm-ui STATIC
    src/ui/stateutils.h
    src/ui/stateutils.cpp
    src/ui/tunneldialog.h
    src/ui/tunneldialog.cpp
    src/ui/profiledialog.h
    src/ui/profiledialog.cpp
    src/ui/mainwindow.h
    src/ui/mainwindow.cpp
    src/resources.qrc
)
target_include_directories(kstm-ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kstm-ui PUBLIC
    kstm-core
    Qt6::Widgets
    KF6::ConfigCore
    KF6::CoreAddons
    KF6::DBusAddons
    KF6::I18n
    KF6::Notifications
    KF6::StatusNotifierItem
    KF6::WidgetsAddons
)
target_compile_options(kstm-ui PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)

add_executable(kstm src/app/main.cpp)
target_link_libraries(kstm PRIVATE kstm-ui)
target_compile_options(kstm PRIVATE -Wall -Wextra -Wpedantic)

install(TARGETS kstm RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

configure_file(data/kstm.desktop.in "${CMAKE_CURRENT_BINARY_DIR}/${KSTM_APP_ID}.desktop" @ONLY)
configure_file(data/kstm.metainfo.xml.in
    "${CMAKE_CURRENT_BINARY_DIR}/${KSTM_APP_ID}.metainfo.xml" @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${KSTM_APP_ID}.desktop"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${KSTM_APP_ID}.metainfo.xml"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES icons/kstm.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME "${KSTM_APP_ID}.svg")

find_package(Gettext REQUIRED)
ki18n_install(po)

if(KSTM_BUILD_TESTS)
    enable_testing()
    function(kstm_add_test target source)
        add_executable(${target} ${source})
        target_link_libraries(${target} PRIVATE kstm-core Qt6::Test)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        add_test(NAME ${target} COMMAND ${target})
        set_tests_properties(${target} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endfunction()

    kstm_add_test(test_domain tests/unit/test_domain.cpp)
    kstm_add_test(test_commandbuilder tests/unit/test_commandbuilder.cpp)
    kstm_add_test(test_profilestore tests/unit/test_profilestore.cpp)
    kstm_add_test(test_importers tests/unit/test_importers.cpp)
    kstm_add_test(test_connectioncontroller tests/unit/test_connectioncontroller.cpp)
    kstm_add_test(test_profilemanager tests/unit/test_profilemanager.cpp)
    kstm_add_test(test_autostart tests/unit/test_autostart.cpp)

    add_executable(test_ui tests/unit/test_ui.cpp)
    target_link_libraries(test_ui PRIVATE kstm-ui Qt6::Test)
    target_compile_options(test_ui PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME test_ui COMMAND test_ui)
    set_tests_properties(test_ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    if(KSTM_BUILD_INTEGRATION_TESTS)
        add_executable(test_sshd_integration tests/integration/test_sshd_integration.cpp)
        target_link_libraries(test_sshd_integration PRIVATE kstm-core Qt6::Test)
        target_compile_options(test_sshd_integration PRIVATE -Wall -Wextra -Wpedantic)
        add_test(NAME test_sshd_integration COMMAND test_sshd_integration)
        set_tests_properties(test_sshd_integration PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
            TIMEOUT 120
        )
    endif()
endif()
