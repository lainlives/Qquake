# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_subdirectory(proto)
add_subdirectory(core)
add_subdirectory(daemon)
add_subdirectory(bridge)
add_subdirectory(cli)
add_subdirectory(client)
add_subdirectory(ui)

add_executable(qqk main.cpp)

target_include_directories(qqk PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_BINARY_DIR}"
)

configure_file(qquake_version.h.in "${CMAKE_CURRENT_BINARY_DIR}/qquake_version.h" @ONLY)

target_link_libraries(qqk PRIVATE
    qqk_bridge
    qqk_cli
    qqk_client
    qqk_core
    qqk_daemon
    qqk_proto
    qqk_ui
    qqk_warnings
    Qt6::Core
    Qt6::Network
    Qt6::Widgets
)

install(TARGETS qqk RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
