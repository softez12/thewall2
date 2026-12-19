cmake_minimum_required(VERSION 3.20)
project(TheWall2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_definitions(-DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -DNOMINMAX)

add_executable(TheWall2 WIN32
    src/main.cpp
    src/auth.cpp
    src/injector.cpp
    src/ui.cpp
    src/crypto.cpp
    resources/app.rc
)

target_link_libraries(TheWall2
    winhttp
    gdiplus
    winmm
    advapi32
    user32
    gdi32
    shell32
    shlwapi
)

if(MSVC)
    target_compile_options(TheWall2 PRIVATE /MT)
endif()

if(EXISTS "${CMAKE_SOURCE_DIR}/resources/bg.png")
    add_custom_command(TARGET TheWall2 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:TheWall2>/resources"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/resources/bg.png"
            "$<TARGET_FILE_DIR:TheWall2>/resources/bg.png"
    )
endif()

if(EXISTS "${CMAKE_SOURCE_DIR}/resources/click.wav")
    add_custom_command(TARGET TheWall2 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:TheWall2>/resources"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/resources/click.wav"
            "$<TARGET_FILE_DIR:TheWall2>/resources/click.wav"
    )
endif()
