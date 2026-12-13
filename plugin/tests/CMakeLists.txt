# Tests of the wrapper: saved projects, parameters reaching the chain, bus
# layouts. They use the plugin's own compiled code, so JUCE is not built twice.
add_executable(test_plugin test_plugin.cpp)
target_include_directories(test_plugin PRIVATE
    $<TARGET_PROPERTY:Parallux,INCLUDE_DIRECTORIES>)
target_compile_definitions(test_plugin PRIVATE
    $<TARGET_PROPERTY:Parallux,COMPILE_DEFINITIONS>)
target_link_libraries(test_plugin PRIVATE Parallux)
set_target_properties(test_plugin PROPERTIES FOLDER "Tests")
add_test(NAME plugin COMMAND test_plugin)
# The tests keep whole processors as locals, several to a function; a host makes them on the heap.
# Under AddressSanitizer, which pads every local, that outgrows Windows' 1 MB stack (D-152).
if(MSVC)
    target_link_options(test_plugin PRIVATE /STACK:33554432)
endif()

# What the window costs (step 5b): run by hand, not by ctest, since it depends on the machine.
# Windows only: it reads Windows' thread cycle counts.
if(NOT WIN32)
    return()
endif()
add_executable(ui_cpu ui_cpu.cpp)
target_include_directories(ui_cpu PRIVATE
    $<TARGET_PROPERTY:Parallux,INCLUDE_DIRECTORIES>)
target_compile_definitions(ui_cpu PRIVATE
    $<TARGET_PROPERTY:Parallux,COMPILE_DEFINITIONS>)
target_link_libraries(ui_cpu PRIVATE Parallux)
set_target_properties(ui_cpu PROPERTIES FOLDER "Tests")
