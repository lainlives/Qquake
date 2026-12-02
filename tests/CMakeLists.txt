# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_subdirectory(protocol)
add_subdirectory(unit)
add_subdirectory(ui)
add_subdirectory(integration)

add_test(NAME cli_version COMMAND $<TARGET_FILE:qqk> version)
set_tests_properties(cli_version PROPERTIES
    LABELS "unit"
    PASS_REGULAR_EXPRESSION "qqk ${PROJECT_VERSION}"
)

add_test(NAME cli_doctor COMMAND $<TARGET_FILE:qqk> doctor --socket /nonexistent/qqk-test.sock)
set_tests_properties(cli_doctor PROPERTIES
    LABELS "unit"
    PASS_REGULAR_EXPRESSION "connect not-running"
)
