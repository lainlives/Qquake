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

add_executable(qqk_tabbed_window_test tabbed_window_test.cpp)
target_link_libraries(qqk_tabbed_window_test PRIVATE
    qqk_client
    qqk_ui
    qqk_warnings
    Qt6::Network
    Qt6::Test
    Qt6::Widgets
)
target_compile_definitions(qqk_tabbed_window_test PRIVATE
    QQK_BINARY="$<TARGET_FILE:qqk>"
)
add_test(NAME ui_tabbed_window COMMAND qqk_tabbed_window_test)
set_tests_properties(ui_tabbed_window PROPERTIES
    LABELS "integration;ui"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 30
)

add_executable(qqk_theme_test theme_test.cpp)
target_link_libraries(qqk_theme_test PRIVATE
    qqk_ui
    qqk_warnings
    Qt6::Test
)
add_test(NAME ui_theme COMMAND qqk_theme_test)
set_tests_properties(ui_theme PROPERTIES LABELS "unit;ui")
