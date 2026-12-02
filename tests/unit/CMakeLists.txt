# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_executable(qqk_ids_test ids_test.cpp)

target_link_libraries(qqk_ids_test PRIVATE
    qqk_core
    qqk_warnings
    Qt6::Test
)

add_test(NAME core_ids COMMAND qqk_ids_test)
set_tests_properties(core_ids PROPERTIES LABELS "unit")

add_executable(qqk_snapshot_test snapshot_test.cpp)
target_link_libraries(qqk_snapshot_test PRIVATE
    qqk_core
    qqk_warnings
    Qt6::Test
)
add_test(NAME core_snapshot COMMAND qqk_snapshot_test)
set_tests_properties(core_snapshot PROPERTIES LABELS "unit")

add_executable(qqk_terminalmodel_test terminalmodel_test.cpp)
target_link_libraries(qqk_terminalmodel_test PRIVATE
    qqk_core
    qqk_warnings
    Qt6::Test
)
add_test(NAME core_terminalmodel COMMAND qqk_terminalmodel_test)
set_tests_properties(core_terminalmodel PROPERTIES LABELS "unit")

add_executable(qqk_profiles_test profiles_test.cpp)
target_link_libraries(qqk_profiles_test PRIVATE
    qqk_core
    qqk_warnings
    Qt6::Test
)
add_test(NAME core_profiles COMMAND qqk_profiles_test)
set_tests_properties(core_profiles PROPERTIES LABELS "unit")
