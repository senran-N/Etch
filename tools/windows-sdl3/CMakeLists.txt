cmake_minimum_required(VERSION 3.24)
project(EtchWindowsSDL3 LANGUAGES C)

if (NOT WIN32)
    message(FATAL_ERROR "The Etch D3D12 SDL3 package targets Windows.")
endif ()

include(ExternalProject)
find_package(Git REQUIRED)

option(ETCH_SDL_VIDEO_IMPORT "Expose Etch's sample-only D3D12 video texture bridge" OFF)
if(ETCH_SDL_VIDEO_IMPORT)
    set(_etch_video_patch "${CMAKE_CURRENT_LIST_DIR}/d3d12-video-import.patch")
endif()
ExternalProject_Add(etch_windows_sdl3
    URL "https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/release-3.4.22"
    URL_HASH SHA256=57f2e10625fcc9190e3393d1c28dc9162e86c72414c50fff679d3e3c3519c349
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    TLS_VERIFY TRUE
    # Apply within the SDL archive even when the build directory is inside Etch's checkout.
    PATCH_COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}"
        "${GIT_EXECUTABLE}" apply
        "${CMAKE_CURRENT_LIST_DIR}/d3d12-reuse-probe.patch"
        "${CMAKE_CURRENT_LIST_DIR}/vulkan-adaptive-pages.patch"
        "${CMAKE_CURRENT_LIST_DIR}/vulkan-nonblocking-acquire.patch" ${_etch_video_patch}
    INSTALL_DIR "${CMAKE_CURRENT_BINARY_DIR}/install"
    CMAKE_ARGS
        "-DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}"
        "-DCMAKE_BUILD_TYPE:STRING=${CMAKE_BUILD_TYPE}"
        "-DCMAKE_INSTALL_PREFIX:PATH=<INSTALL_DIR>"
        -DSDL_REVISION:STRING=SDL-release-3.4.22-0-g4efb4a0d9
        "-DSDL_VENDOR_INFO:STRING=Etch GPU patches"
        -DSDL_SHARED=ON
        -DSDL_STATIC=OFF
        -DSDL_TESTS=OFF
        -DSDL_TEST_LIBRARY=OFF
        -DSDL_EXAMPLES=OFF
)
