# ---------------------------------------------------------------------------
# Music Plugins — top-level build
#
# Every folder inside plugins/ that contains a CMakeLists.txt is treated as one
# plugin and added to the build automatically. To start a new plugin, create
# plugins/<NewPlugin>/CMakeLists.txt and re-run CMake.
# ---------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.22)

project(MusicPlugins VERSION 0.1.0 LANGUAGES C CXX)

# macOS: build universal binaries (Apple Silicon + Intel) and support
# macOS 11 Big Sur and newer. These must be set before JUCE is pulled in.
if(APPLE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    endif()
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Put every built plugin under build/<config>/... in a predictable place.
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Shared CMake helpers (JUCE download, common compile settings).
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(FetchJUCE)

# Option so CI or a quick local build can skip tests.
option(MUSIC_PLUGINS_BUILD_TESTS "Build unit-test executables" ON)
if(MUSIC_PLUGINS_BUILD_TESTS)
    enable_testing()
endif()

# Discover and add every plugin folder.
file(GLOB plugin_dirs LIST_DIRECTORIES true "${CMAKE_CURRENT_SOURCE_DIR}/plugins/*")
foreach(dir IN LISTS plugin_dirs)
    if(IS_DIRECTORY "${dir}" AND EXISTS "${dir}/CMakeLists.txt")
        get_filename_component(plugin_name "${dir}" NAME)
        message(STATUS "Adding plugin: ${plugin_name}")
        add_subdirectory("${dir}")
    endif()
endforeach()
