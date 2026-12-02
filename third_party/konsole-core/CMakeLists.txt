# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

file(GLOB_RECURSE QQK_KONSOLE_CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)
list(REMOVE_ITEM QQK_KONSOLE_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/characters/CharacterWidth.src.cpp"
)

add_library(qqk_konsole_core STATIC ${QQK_KONSOLE_CORE_SOURCES})

target_include_directories(qqk_konsole_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/characters"
    "${CMAKE_CURRENT_SOURCE_DIR}/decoders"
    "${CMAKE_CURRENT_SOURCE_DIR}/history"
    "${CMAKE_CURRENT_SOURCE_DIR}/keyboardtranslator"
    "${CMAKE_CURRENT_SOURCE_DIR}/session"
    "${CMAKE_CURRENT_SOURCE_DIR}/terminalDisplay"
)

target_link_libraries(qqk_konsole_core PUBLIC
    qqk_warnings
    KF6::I18n
    KF6::KIOCore
    KF6::Notifications
    KF6::Pty
    Qt6::Core
    Qt6::Gui
    Qt6::Multimedia
    Qt6::Network
    Qt6::Widgets
)
