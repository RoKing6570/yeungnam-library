cmake_minimum_required(VERSION 3.16)
project(CheongunSillok VERSION 3.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE MODULE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/modules/*.cpp")

set(ENGINE_SOURCES
    engine/logger.cpp
    engine/theme.cpp
    engine/ui_kit.cpp
    engine/app.cpp
)

if(WIN32 OR MINGW)
    set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
    set(IMGUI_SOURCES
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp
        ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
        ${IMGUI_DIR}/backends/imgui_impl_opengl2.cpp
    )

    add_executable(CheongunSillok WIN32
        src/main.cpp
        ${ENGINE_SOURCES}
        ${MODULE_SOURCES}
        ${IMGUI_SOURCES}
        resources/resource.rc
    )

    target_include_directories(CheongunSillok PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${IMGUI_DIR}
        ${IMGUI_DIR}/backends
    )

    target_compile_definitions(CheongunSillok PRIVATE
        CHEONGUN_HAS_IMGUI=1
        UNICODE
        _UNICODE
        _WIN32_WINNT=0x0601
    )

    if(MINGW)
        target_compile_options(CheongunSillok PRIVATE -Wall -Wextra -O2 -municode)
        target_link_options(CheongunSillok PRIVATE
            -municode
            -mwindows
            -static
            -static-libgcc
            -static-libstdc++
        )
    endif()

    target_link_libraries(CheongunSillok PRIVATE
        opengl32
        gdi32
        user32
        shell32
        dwmapi
    )
else()
    add_executable(test_engine
        ${ENGINE_SOURCES}
        ${MODULE_SOURCES}
        tests/test_engine.cpp
    )
    target_include_directories(test_engine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_options(test_engine PRIVATE -Wall -Wextra -O2)
endif()
