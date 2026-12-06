cmake_minimum_required(VERSION 3.22)

project(Format2Others
    VERSION 1.0.0
    DESCRIPTION "Modern C++20 FFmpeg C API + Qt 6 (QML) Audio/Video Format Converter"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(F2O_BUILD_GUI "Build Qt 6 (Qt Quick / QML) desktop/mobile GUI application" ON)
option(F2O_BUILD_CLI "Build f2o-cli command-line tool" ON)
option(F2O_BUILD_TESTS "Build GoogleTest unit and integration test suite" ON)
option(F2O_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# Shared compiler warning/sanitizer interface target
add_library(f2o_project_options INTERFACE)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(f2o_project_options INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Wno-missing-field-initializers
    )
    if(F2O_ENABLE_SANITIZERS)
        target_compile_options(f2o_project_options INTERFACE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -g
        )
        target_link_options(f2o_project_options INTERFACE
            -fsanitize=address,undefined
        )
    endif()
elseif(MSVC)
    target_compile_options(f2o_project_options INTERFACE /W4 /utf-8)
endif()

# Locate FFmpeg C API libraries (with mobile cross-compile hook via FFMPEG_ROOT)
if(ANDROID OR IOS)
    if(NOT DEFINED FFMPEG_ROOT)
        message(FATAL_ERROR
            "For Android/iOS builds, set -DFFMPEG_ROOT=/path/to/ffmpeg-prebuilt-for-target. "
            "See docs/mobile-build.md for details.")
    endif()
    add_library(f2o_ffmpeg INTERFACE)
    target_include_directories(f2o_ffmpeg INTERFACE "${FFMPEG_ROOT}/include")
    target_link_directories(f2o_ffmpeg INTERFACE "${FFMPEG_ROOT}/lib")
    target_link_libraries(f2o_ffmpeg INTERFACE
        avformat avcodec avfilter swscale swresample avutil
    )
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
        libavformat
        libavcodec
        libavfilter
        libswscale
        libswresample
        libavutil
    )
    add_library(f2o_ffmpeg INTERFACE)
    target_link_libraries(f2o_ffmpeg INTERFACE PkgConfig::FFMPEG)
endif()

add_subdirectory(core)

if(F2O_BUILD_CLI)
    add_subdirectory(cli)
endif()

if(F2O_BUILD_GUI)
    add_subdirectory(app)
endif()

if(F2O_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
