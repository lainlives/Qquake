# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_library(qqk_core STATIC
    ansidecoder.cpp
    ansidecoder.h
    ids.cpp
    ids.h
    pane.cpp
    pane.h
    paths.cpp
    paths.h
    profiles.cpp
    profiles.h
    sessionprofile.cpp
    sessionprofile.h
    snapshot.cpp
    snapshot.h
    terminalhistory.cpp
    terminalhistory.h
    terminalmodel.cpp
    terminalmodel.h
    workspace.cpp
    workspace.h
)

add_library(Qqk::Core ALIAS qqk_core)

target_include_directories(qqk_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")

target_link_libraries(qqk_core PUBLIC
    qqk_konsole_core
    qqk_proto
    qqk_warnings
    Qt6::Core
)
