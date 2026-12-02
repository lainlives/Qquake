# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_library(qqk_cli STATIC
    doctor.cpp
    doctor.h
)

add_library(Qqk::Cli ALIAS qqk_cli)

target_include_directories(qqk_cli PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")

target_link_libraries(qqk_cli PUBLIC
    qqk_proto
    qqk_warnings
    Qt6::Core
    Qt6::Network
)
