# SPDX-FileCopyrightText: 2026 LingmoOS Contributors
# SPDX-License-Identifier: GPL-3.0-or-later

add_executable(lingmo-font-viewer-capture capture.cpp)
target_include_directories(lingmo-font-viewer-capture PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(lingmo-font-viewer-capture PRIVATE font-ui Lingmo::SDK)

add_test(NAME font-viewer-preview
         COMMAND lingmo-font-viewer-capture ${CMAKE_CURRENT_BINARY_DIR}/preview)
