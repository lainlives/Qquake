# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_executable(qqk_daemon_integration_test daemon_test.cpp)

target_link_libraries(qqk_daemon_integration_test PRIVATE
    qqk_client
    qqk_proto
    qqk_warnings
    Qt6::Network
    Qt6::Test
)

target_compile_definitions(qqk_daemon_integration_test PRIVATE
    QQK_BINARY="$<TARGET_FILE:qqk>"
)

add_test(NAME daemon_integration COMMAND qqk_daemon_integration_test)
set_tests_properties(daemon_integration PROPERTIES
    LABELS "integration"
    TIMEOUT 40
)
