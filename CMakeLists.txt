cmake_minimum_required(VERSION 3.16)
project(TheWall2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_executable(TheWall2 WIN32
    src/main.cpp
    src/ui.cpp
    src/auth.cpp
    src/profile.cpp
    src/cheats.cpp
    src/injector.cpp
    src/presence.cpp
    src/api.cpp
    src/crypto.cpp
    src/badges.cpp
    resources/app.rc
)

target_include_directories(TheWall2 PRIVATE src)

# .rc подключает app.ico/app.manifest относительными путями
set_source_files_properties(resources/app.rc PROPERTIES
    COMPILE_FLAGS "/I \"${CMAKE_CURRENT_SOURCE_DIR}/resources\"")

target_compile_definitions(TheWall2 PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

target_compile_options(TheWall2 PRIVATE
    /utf-8
    /W3
    /permissive-
    $<$<CONFIG:Release>:/O2 /GL>
)

target_link_options(TheWall2 PRIVATE
    /MANIFEST:NO
    $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>
)

target_link_libraries(TheWall2 PRIVATE
    gdiplus
    gdi32
    user32
    winmm
    dwmapi
    shell32
    shlwapi
    ole32
    comctl32
    winhttp
    bcrypt
    advapi32
    comdlg32
)
