# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_library(qqk_proto STATIC
    frame.cpp
    frame.h
    messages.cpp
    messages.h
    preamble.h
    version.h
)

add_library(Qqk::Proto ALIAS qqk_proto)

target_include_directories(qqk_proto PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")

target_link_libraries(qqk_proto PUBLIC
    qqk_warnings
    Qt6::Core
)
