cmake_minimum_required(VERSION 3.25)

project(Parallux
    VERSION 0.1.0
    DESCRIPTION "Parallux: As Above So Below - spatial expander by Buff Terrier Audio"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Static MSVC runtime, so users never need the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(PX_BUILD_PLUGIN "Build the JUCE plugin (VST3, CLAP, Standalone)" OFF)
option(PX_BUILD_TESTS  "Build the DSP unit tests" ON)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Nothing is ever downloaded at build time. Dependencies arrive as pinned
# submodules under libs/ when PX_BUILD_PLUGIN is first switched on.
set(FETCHCONTENT_FULLY_DISCONNECTED ON CACHE BOOL "Never download dependencies" FORCE)

if(PX_BUILD_TESTS)
    enable_testing()
endif()

# Framework-free DSP core. No JUCE, no allocation, no locks, no file I/O.
add_subdirectory(dsp)

# Offline render tool. Builds without JUCE, so a bad render is always the DSP's
# fault and never the plugin wrapper's. It also owns the null test, which is the
# gate every later module is measured against.
add_subdirectory(render)

if(PX_BUILD_PLUGIN)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/JUCE/CMakeLists.txt")
        message(FATAL_ERROR
            "libs/JUCE is missing. Run: .\\scripts\\setup-plugin.ps1")
    endif()
    add_subdirectory(libs/JUCE)

    # CLAP is a bonus format. Its absence must never stop the VST3 building,
    # because the VST3 is what gets loaded in FL and judged by ear.
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/clap-juce-extensions/CMakeLists.txt")
        add_subdirectory(libs/clap-juce-extensions EXCLUDE_FROM_ALL)
    else()
        message(STATUS "clap-juce-extensions not present: building VST3 and Standalone only")
    endif()

    add_subdirectory(plugin)
endif()
