cmake_minimum_required(VERSION 3.27)

project(hypralttab
    DESCRIPTION "hypralttab plugin for Hyprland"
    VERSION 0.1
)

set(CMAKE_CXX_STANDARD 23)

add_library(hypralttab SHARED
    main.cpp
    Config.cpp
    Icons.cpp
    AltTab.cpp
)

find_package(PkgConfig REQUIRED)
pkg_search_module(lua REQUIRED IMPORTED_TARGET "lua5.4>=5.4" "lua>=5.4")
pkg_check_modules(deps REQUIRED IMPORTED_TARGET
    hyprland
    libdrm
    libinput
    libudev
    pangocairo
    pixman-1
    wayland-server
    xkbcommon
)
target_link_libraries(hypralttab PRIVATE rt PkgConfig::deps PkgConfig::lua)

install(TARGETS hypralttab)
