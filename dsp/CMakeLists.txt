# The DSP core. Header-only for now; .cpp files join as they land.
add_library(px_dsp INTERFACE)
target_include_directories(px_dsp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(px_dsp INTERFACE cxx_std_17)

if(MSVC)
    target_compile_options(px_dsp INTERFACE /W4 /fp:fast)
else()
    target_compile_options(px_dsp INTERFACE -Wall -Wextra -ffast-math)
endif()

if(PX_BUILD_TESTS)
    add_subdirectory(tests)
endif()
