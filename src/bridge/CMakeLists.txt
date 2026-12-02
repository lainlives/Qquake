# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_library(qqk_bridge STATIC
    bridge.cpp
    bridge.h
)

add_library(Qqk::Bridge ALIAS qqk_bridge)

target_include_directories(qqk_bridge PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")

target_link_libraries(qqk_bridge PUBLIC
    qqk_proto
    qqk_warnings
    Qt6::Core
)
