# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_subdirectory(proto)

add_executable(qqk main.cpp)

target_include_directories(qqk PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_BINARY_DIR}"
)

configure_file(qquake_version.h.in "${CMAKE_CURRENT_BINARY_DIR}/qquake_version.h" @ONLY)

target_link_libraries(qqk PRIVATE
    qqk_proto
    qqk_warnings
    Qt6::Core
)

install(TARGETS qqk RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
