# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.21)

project(Qquake
    VERSION 0.1.0
    DESCRIPTION "Network-transparent terminal emulator and multiplexer"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

include(GNUInstallDirs)
include(CTest)

option(QQK_BUILD_TESTS "Build Qquake tests" ${BUILD_TESTING})
option(QQK_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Multimedia Network Widgets)
find_package(KF6Pty 6.12 REQUIRED)
find_package(KF6I18n 6.12 REQUIRED)
find_package(KF6KIO 6.12 REQUIRED)
find_package(KF6Notifications 6.12 REQUIRED)
if(QQK_BUILD_TESTS)
    find_package(Qt6 6.6 REQUIRED COMPONENTS Test)
    enable_testing()
endif()

add_library(qqk_warnings INTERFACE)
target_compile_options(qqk_warnings INTERFACE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall>
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wextra>
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wpedantic>
    $<$<BOOL:${QQK_WARNINGS_AS_ERRORS}>:-Werror>
)

add_subdirectory(third_party/konsole-core)
add_subdirectory(data)
add_subdirectory(src)

if(QQK_BUILD_TESTS)
    add_subdirectory(tests)
endif()
