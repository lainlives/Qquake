# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_executable(qqk_terminalview_test terminalview_test.cpp)

target_link_libraries(qqk_terminalview_test PRIVATE
    qqk_core
    qqk_ui
    qqk_warnings
    Qt6::Test
    Qt6::Widgets
)

add_test(NAME ui_terminalview COMMAND qqk_terminalview_test)
set_tests_properties(ui_terminalview PROPERTIES
    LABELS "unit;ui"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
