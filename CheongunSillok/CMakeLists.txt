cmake_minimum_required(VERSION 3.16)
project(CheongunSillok VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(WIN32 OR MINGW)
    add_executable(CheongunSillok WIN32
        src/main.cpp
        src/storage.cpp
        src/nfc_reader.cpp
        src/app_gui.cpp
        resources/resource.rc
    )

    target_include_directories(CheongunSillok PRIVATE include)
    target_compile_definitions(CheongunSillok PRIVATE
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
        winscard
        comctl32
        comdlg32
        gdi32
        user32
        ole32
    )
else()
    add_executable(test_storage
        src/storage.cpp
        tests/test_storage.cpp
    )
    target_include_directories(test_storage PRIVATE include)
    target_compile_options(test_storage PRIVATE -Wall -Wextra -O2)
endif()
