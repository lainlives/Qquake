# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_library(qqk_ui STATIC
    guimain.cpp
    guimain.h
    mainwindow.cpp
    mainwindow.h
    terminalview.cpp
    terminalview.h
)

add_library(Qqk::Ui ALIAS qqk_ui)

target_include_directories(qqk_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")

target_link_libraries(qqk_ui PUBLIC
    qqk_client
    qqk_core
    qqk_proto
    qqk_warnings
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Widgets
)
