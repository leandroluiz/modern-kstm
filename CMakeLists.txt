# SPDX-FileCopyrightText: 2026 KSTM Modern contributors
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.24)

project(kstm-modern VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(KSTM_BUILD_TESTS "Build unit tests" ${BUILD_TESTING})
option(KSTM_BUILD_INTEGRATION_TESTS "Build tests that require a local sshd and ssh-keygen" OFF)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network Widgets Test)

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
)
target_include_directories(kstm-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kstm-core PUBLIC Qt6::Core Qt6::Network)
target_compile_options(kstm-core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)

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
endif()
