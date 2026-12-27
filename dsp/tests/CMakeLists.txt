# Plain executables with their own main(), so the core can be tested with
# nothing installed but a compiler. Catch2 arrives with the plugin target.
#
# Add a name here as its test file lands: test_<name>.cpp.
foreach(t null ms decorr guard modes haas crossover pan lfo bands panner solo meter transient distance fdn space room shifter harmonic shimmer delay wet below under water ease soft axis shaper texture granular envelopes bright own free scoop assign eq)
    add_executable(test_${t} test_${t}.cpp)
    target_link_libraries(test_${t} PRIVATE px_dsp)
    set_target_properties(test_${t} PROPERTIES FOLDER "Tests")
    add_test(NAME ${t} COMMAND test_${t})
endforeach()
