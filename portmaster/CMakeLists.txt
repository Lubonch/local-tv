cmake_minimum_required(VERSION 3.16)
project(localtv_portmaster VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LOCALTV_BUILD_APP "Build the SDL2/libmpv graphical application" ON)
option(LOCALTV_BUILD_TESTS "Build unit tests" ON)

add_library(localtv_core STATIC
    src/config.cpp
    src/m3u_parser.cpp
    src/channel_scanner.cpp
    src/zapping_controller.cpp
    src/display_layout.cpp
    src/input_mapper.cpp
    src/weather_service.cpp
)

target_include_directories(localtv_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_options(localtv_core PRIVATE
    -Wall -Wextra -Wpedantic
)

find_package(Threads REQUIRED)
target_link_libraries(localtv_core PUBLIC Threads::Threads)

if(LOCALTV_BUILD_APP)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)
    pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
    pkg_check_modules(PNG REQUIRED IMPORTED_TARGET libpng)
    pkg_check_modules(CURL REQUIRED IMPORTED_TARGET libcurl)

    pkg_check_modules(GLESV2 IMPORTED_TARGET glesv2)
    pkg_check_modules(OPENGL IMPORTED_TARGET gl)

    if(NOT GLESV2_FOUND AND NOT OPENGL_FOUND)
        message(FATAL_ERROR "Neither glesv2 nor OpenGL (gl) development libraries were found")
    endif()

    add_executable(localtv
        src/http_client.cpp
        src/png_loader.cpp
        src/gl2d_renderer.cpp
        src/text_renderer.cpp
        src/mpv_player.cpp
        src/display_backend.cpp
        src/ui_renderer.cpp
        src/main.cpp
    )

    target_compile_options(localtv PRIVATE
        -Wall -Wextra
    )

    target_link_libraries(localtv PRIVATE
        localtv_core
        PkgConfig::SDL2
        PkgConfig::MPV
        PkgConfig::FREETYPE
        PkgConfig::PNG
        PkgConfig::CURL
    )

    if(GLESV2_FOUND)
        target_compile_definitions(localtv PRIVATE LOCALTV_HAS_GLES2=1)
        target_link_libraries(localtv PRIVATE PkgConfig::GLESV2)
    endif()
    if(OPENGL_FOUND)
        target_compile_definitions(localtv PRIVATE LOCALTV_HAS_GL=1)
        target_link_libraries(localtv PRIVATE PkgConfig::OPENGL)
    endif()
endif()

if(LOCALTV_BUILD_TESTS)
    enable_testing()

    add_executable(localtv_tests
        tests/test_main.cpp
        tests/test_config.cpp
        tests/test_channel_scanner.cpp
        tests/test_m3u_parser.cpp
        tests/test_zapping_controller.cpp
        tests/test_weather_service.cpp
        tests/test_display_layout.cpp
        tests/test_input_mapper.cpp
    )

    target_include_directories(localtv_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/tests
    )

    target_compile_options(localtv_tests PRIVATE
        -Wall -Wextra -Wpedantic
    )

    target_link_libraries(localtv_tests PRIVATE localtv_core)

    add_test(NAME localtv_unit_tests COMMAND localtv_tests)
endif()
