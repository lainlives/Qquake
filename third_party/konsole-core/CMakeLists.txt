# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_library(qqk_konsole_core STATIC
    Pty.cpp
    Pty.h
)

target_include_directories(qqk_konsole_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

target_link_libraries(qqk_konsole_core PUBLIC
    qqk_warnings
    KF6::Pty
    Qt6::Core
)
