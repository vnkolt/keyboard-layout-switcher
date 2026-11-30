cmake_minimum_required(VERSION 3.16)

project(KeyboardLayoutSwitcher VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(PkgConfig REQUIRED)

pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0)
pkg_check_modules(X11 REQUIRED IMPORTED_TARGET x11)

add_executable(keyboard-layout-switcher
    src/main.cpp

    src/core/inputSource.h
    src/core/IKeyboardLayoutManager.h

    src/backends/cinnamon/CinnamonLayoutManager.h
    src/backends/cinnamon/CinnamonLayoutManager.cpp

    src/x11/HotkeyListener.h
    src/x11/HotkeyListener.cpp
)

target_link_libraries(keyboard-layout-switcher
    PRIVATE
        PkgConfig::GIO
        PkgConfig::X11
)

target_include_directories(keyboard-layout-switcher PRIVATE src)

target_compile_options(keyboard-layout-switcher
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)