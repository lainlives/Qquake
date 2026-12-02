# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_library(qqk_client STATIC
    connection.cpp
    connection.h
)

add_library(Qqk::Client ALIAS qqk_client)

target_include_directories(qqk_client PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")

target_link_libraries(qqk_client PUBLIC
    qqk_core
    qqk_proto
    qqk_warnings
    Qt6::Core
    Qt6::Network
)
