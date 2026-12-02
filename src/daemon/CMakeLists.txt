# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_library(qqk_daemon STATIC
    clientconnection.cpp
    clientconnection.h
    daemon.cpp
    daemon.h
    logging.cpp
    logging.h
)

add_library(Qqk::Daemon ALIAS qqk_daemon)

target_include_directories(qqk_daemon PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")

target_link_libraries(qqk_daemon PUBLIC
    qqk_core
    qqk_proto
    qqk_warnings
    Qt6::Core
    Qt6::Network
)
