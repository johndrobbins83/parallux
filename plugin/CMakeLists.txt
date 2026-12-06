# The JUCE wrapper. Everything audible lives in dsp/; this layer only moves
# samples and parameters between the host and that core. If a bug can be heard,
# it should be reproducible in the render tool without JUCE present.

# The standalone is opt-in. Windows will not let the linker overwrite a running
# executable, so if it is open the whole build fails with LNK1104 even though
# the VST3 is fine.
option(PX_STANDALONE "Also build the standalone app" OFF)

# Installing to the system VST3 folder after every build fails whenever a host
# has the plugin loaded, and takes the whole build down with it. Off by default:
# the build produces the VST3 in build/.
#
# To install it for real: cmake -B build -DPX_INSTALL=ON, with no host running.
option(PX_INSTALL "Copy the built plugin into the system VST3 folder" OFF)

set(PX_FORMATS VST3)
if(PX_STANDALONE)
    list(APPEND PX_FORMATS Standalone)
endif()

juce_add_plugin(Parallux
    COMPANY_NAME            "Buff Terrier Audio"
    BUNDLE_ID               com.buffterrieraudio.parallux
    PLUGIN_MANUFACTURER_CODE Btra
    PLUGIN_CODE             Prlx
    FORMATS                 ${PX_FORMATS}
    PRODUCT_NAME            "Parallux"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        TRUE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${PX_INSTALL}
    VST3_CATEGORIES         Fx Spatial Stereo)

target_sources(Parallux PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp
    BandEditor.cpp
    FieldDisplay.cpp
    MeterDisplay.cpp
    Console.cpp)

# The front panel's font (IBM Plex Sans, SIL OFL 1.1, its licence beside it) and the wordmark.
juce_add_binary_data(ParalluxData SOURCES
    resources/IBMPlexSans-Medium.ttf
    resources/IBMPlexSans-SemiBold.ttf
    resources/IBMPlexSans-Bold.ttf
    resources/IBMPlexSans-OFL.txt
    resources/parallux-wordmark.svg)
set_target_properties(ParalluxData PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_include_directories(Parallux PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(Parallux PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0

    # Parallux decodes nothing, so every codec juce_audio_formats compiles in by
    # default is dead weight in the shipped DLL.
    JUCE_USE_FLAC=0
    JUCE_USE_OGGVORBIS=0
    JUCE_USE_MP3AUDIOFORMAT=0
    JUCE_USE_WINDOWS_MEDIA_FORMAT=0)

# Only what is used. The DSP here is framework-free by design, so juce_dsp is
# deliberately absent; juce_audio_utils is only needed by the standalone.
target_link_libraries(Parallux PRIVATE
    px_dsp
    ParalluxData
    juce::juce_audio_processors
    juce::juce_gui_basics
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

if(PX_STANDALONE)
    target_link_libraries(Parallux PRIVATE juce::juce_audio_utils)
endif()

# CLAP, if the extension is present.
if(TARGET clap_juce_extensions)
    clap_juce_extensions_plugin(TARGET Parallux
        CLAP_ID "com.buffterrieraudio.parallux"
        CLAP_FEATURES audio-effect stereo-enhancer spatial)
endif()

if(PX_BUILD_TESTS)
    add_subdirectory(tests)
endif()
