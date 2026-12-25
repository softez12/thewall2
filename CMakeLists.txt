cmake_minimum_required(VERSION 3.16)
project(TheWall2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Принудительно Release, если конфиг не задан
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Отключаем Debug-рантайм — статический runtime, чтобы exe не зависел от VC Redist
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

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
target_link_libraries(TheWall2 PRIVATE
    gdiplus
    winmm
    dwmapi
    shell32
    winhttp
    comdlg32
)

# Убираем консоль и включаем оптимизацию
target_compile_options(TheWall2 PRIVATE
    $<$<CONFIG:Release>:/O2 /GL /GS->
)

target_link_options(TheWall2 PRIVATE
    $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>
)
