cmake_minimum_required(VERSION 3.20)
project(TheWall2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_definitions(-DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -DNOMINMAX)

add_executable(TheWall2 WIN32
    src/main.cpp
    src/auth.cpp
    src/injector.cpp
    src/crypto.cpp
    src/badges.cpp
    src/presence.cpp
    src/profile.cpp
    src/ui.cpp
    resources/app.rc
)

target_link_libraries(TheWall2
    winhttp gdiplus winmm dwmapi advapi32 user32 gdi32 shell32 shlwapi comdlg32 bcrypt
)

if(MSVC)
    target_compile_options(TheWall2 PRIVATE /MT /utf-8)
endif()
