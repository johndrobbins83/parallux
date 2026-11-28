add_executable(render render.cpp)
target_link_libraries(render PRIVATE px_dsp)
target_include_directories(render PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(render PROPERTIES FOLDER "Tools")

# The null test is the harness gate, so ctest runs it on every build.
if(PX_BUILD_TESTS)
    add_test(NAME null_render COMMAND render --null)
    add_test(NAME standard COMMAND render --standard)
endif()

# MSVC deprecates fopen in favour of fopen_s, which is not portable. The render
# tool is a developer utility reading paths we pass it, not untrusted input, so
# the standard call is the right one and the warning is noise.
if(MSVC)
    target_compile_definitions(render PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
