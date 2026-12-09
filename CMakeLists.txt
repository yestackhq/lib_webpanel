# This file is part of lib_webpanel,
# a web app panel with a JavaScript bridge for Desktop App Toolkit apps.
#
# For license and copyright information please follow this link:
# https://github.com/yestackhq/lib_webpanel/blob/main/LEGAL

# Built inside a Desktop App Toolkit project (Telegram Desktop or a fork),
# like lib_webview: add_subdirectory(lib_webpanel) after the desktop-app
# libraries, then link desktop-app::lib_webpanel.

add_library(lib_webpanel STATIC)
add_library(desktop-app::lib_webpanel ALIAS lib_webpanel)
init_target(lib_webpanel)

get_filename_component(src_loc . REALPATH)

nice_target_sources(lib_webpanel ${src_loc}
PRIVATE
    webpanel/webpanel_bridge.cpp
    webpanel/webpanel_bridge.h
    webpanel/webpanel_layout.cpp
    webpanel/webpanel_layout.h
    webpanel/webpanel_panel.cpp
    webpanel/webpanel_panel.h
)

target_include_directories(lib_webpanel
PUBLIC
    ${src_loc}
)

target_link_libraries(lib_webpanel
PUBLIC
    desktop-app::lib_webview
    desktop-app::lib_ui
    desktop-app::lib_base
)
