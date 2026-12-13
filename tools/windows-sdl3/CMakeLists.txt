cmake_minimum_required(VERSION 3.24)
project(EtchWindowsSDL3 LANGUAGES C)

if (NOT WIN32)
    message(FATAL_ERROR "The Etch D3D12 SDL3 package targets Windows.")
endif ()

include(ExternalProject)
find_package(Git REQUIRED)

option(ETCH_SDL_VIDEO_IMPORT "Expose Etch's sample-only D3D12 video texture bridge" OFF)
set(ETCH_SDL_SOURCE "https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/release-3.4.22"
    CACHE STRING "Pinned SDL archive URL or absolute path to a local copy")
# ExternalProject writes the archive name into a CMake script. Native
# Windows separators in a user-provided path would become escape sequences.
if(IS_ABSOLUTE "${ETCH_SDL_SOURCE}")
    file(TO_CMAKE_PATH "${ETCH_SDL_SOURCE}" ETCH_SDL_SOURCE)
endif()
set(_patches d3d12-reuse-probe.patch d3d12-descriptor-pool.patch d3d12-pipeline-cache.patch
    vulkan-adaptive-pages.patch vulkan-nonblocking-acquire.patch vulkan-lifetime.patch
    initial-swapchain.patch)
if(ETCH_SDL_VIDEO_IMPORT)
    list(APPEND _patches d3d12-video-import.patch)
endif()
list(TRANSFORM _patches PREPEND "${CMAKE_CURRENT_LIST_DIR}/")
set(_cache_header "${CMAKE_CURRENT_LIST_DIR}/etch_d3d12_cache.h")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/patches.txt" CONTENT "@_patches@" @ONLY)
ExternalProject_Add(etch_windows_sdl3
    URL "${ETCH_SDL_SOURCE}"
    URL_HASH SHA256=57f2e10625fcc9190e3393d1c28dc9162e86c72414c50fff679d3e3c3519c349
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    TLS_VERIFY TRUE
    # Apply within the SDL archive even when the build directory is inside Etch's checkout.
    PATCH_COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}"
        "${GIT_EXECUTABLE}" apply ${_patches}
    COMMAND "${CMAKE_COMMAND}" -E copy "${_cache_header}" <SOURCE_DIR>/src/gpu/d3d12/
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
# A changed patch set must start from a clean extraction, even on a configuration switch back.
ExternalProject_Add_StepDependencies(etch_windows_sdl3 download
    "${CMAKE_CURRENT_BINARY_DIR}/patches.txt" ${_patches} "${_cache_header}")
