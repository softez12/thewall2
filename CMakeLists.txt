cmake_minimum_required(VERSION 3.16)
project(TheWall2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(TheWall2 WIN32
    src/main.cpp
    src/ui.cpp
    src/auth.cpp
    src/profile.cpp
    src/cheats.cpp
    src/injector.cpp
    src/presence.cpp
    src/crypto.cpp
    src/badges.cpp
)

target_include_directories(TheWall2 PRIVATE src)
target_link_libraries(TheWall2 PRIVATE gdiplus winmm dwmapi shell32 winhttp comdlg32)
