# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_subdirectory(protocol)

add_test(NAME cli_version COMMAND $<TARGET_FILE:qqk> version)
set_tests_properties(cli_version PROPERTIES
    LABELS "unit"
    PASS_REGULAR_EXPRESSION "qqk ${PROJECT_VERSION}"
)
