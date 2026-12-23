cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(ImageToEditor VERSION 1.1.0 LANGUAGES C CXX)

if (NOT WIN32)
    message(FATAL_ERROR "Image to Editor supports Windows x64 only")
endif()
if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Define the GEODE_SDK environment variable")
endif()

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(${PROJECT_NAME} SHARED ${SOURCES})

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

# Still-image WebP decoder only; no command line tools.
CPMAddPackage(
    NAME libwebp
    GITHUB_REPOSITORY webmproject/libwebp
    GIT_TAG v1.6.0
    OPTIONS "WEBP_BUILD_ANIM_UTILS OFF" "WEBP_BUILD_CWEBP OFF" "WEBP_BUILD_DWEBP OFF"
            "WEBP_BUILD_GIF2WEBP OFF" "WEBP_BUILD_IMG2WEBP OFF" "WEBP_BUILD_VWEBP OFF"
            "WEBP_BUILD_WEBPINFO OFF" "WEBP_BUILD_WEBPMUX OFF"
            "WEBP_BUILD_LIBWEBPMUX OFF" "WEBP_BUILD_EXTRAS OFF"
)
CPMAddPackage(
    NAME stb
    GITHUB_REPOSITORY nothings/stb
    GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7
    DOWNLOAD_ONLY YES
)

target_include_directories(${PROJECT_NAME} PRIVATE ${stb_SOURCE_DIR} ${libwebp_SOURCE_DIR}/src)
target_link_libraries(${PROJECT_NAME} webpdecoder)

setup_geode_mod(${PROJECT_NAME})
