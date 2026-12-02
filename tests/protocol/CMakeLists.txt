# SPDX-FileCopyrightText: 2026 The Qquake Authors
# SPDX-License-Identifier: GPL-3.0-only

add_executable(qqk_protocol_frame_test frame_test.cpp)

target_link_libraries(qqk_protocol_frame_test PRIVATE
    qqk_proto
    Qt6::Test
)

target_compile_definitions(qqk_protocol_frame_test PRIVATE
    QQK_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
)

add_test(NAME protocol_frame COMMAND qqk_protocol_frame_test)
set_tests_properties(protocol_frame PROPERTIES LABELS "unit;protocol")
