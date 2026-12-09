# This file is part of lib_webpanel,
# a web app panel with a JavaScript bridge for Desktop App Toolkit apps.
#
# For license and copyright information please follow this link:
# https://github.com/yestackhq/lib_webpanel/blob/main/LEGAL

# Standalone: the layout and bridge only need QtCore, so they are tested
# without the Desktop App Toolkit.
#   cmake -S tests -B build/tests && cmake --build build/tests
#   ctest --test-dir build/tests --output-on-failure

cmake_minimum_required(VERSION 3.16)
project(lib_webpanel_tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Test)

get_filename_component(root_loc .. REALPATH)

add_executable(webpanel_tests
    webpanel_tests.cpp
    ${root_loc}/webpanel/webpanel_bridge.cpp
    ${root_loc}/webpanel/webpanel_layout.cpp
)
target_include_directories(webpanel_tests PRIVATE ${root_loc})
target_link_libraries(webpanel_tests PRIVATE Qt6::Core Qt6::Test)

enable_testing()
add_test(NAME webpanel_tests COMMAND webpanel_tests)
