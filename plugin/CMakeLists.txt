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

# The Audio Unit, for Logic and other Mac hosts: macOS only, and opt-in until a Mac build has been
# checked (DECISIONS item 12, D-161). Steps in docs/MAC_AU.md: cmake -B build -G Xcode -DPX_AU=ON ...
option(PX_AU "Also build the Audio Unit (macOS only)" OFF)

set(PX_FORMATS VST3)
if(PX_STANDALONE)
    list(APPEND PX_FORMATS Standalone)
endif()
if(APPLE AND PX_AU)
    list(APPEND PX_FORMATS AU)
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
    Console.cpp
    Drawer.cpp
    DrawerParts.cpp
    BelowPage.cpp
    RoomPage.cpp
    TexturePage.cpp
    EnvelopePage.cpp
    EnvPanel.cpp
    EqPanel.cpp
    LcrPage.cpp
    GrainsPage.cpp
    MetersPage.cpp
    UserSettings.cpp
    UpdateCheck.cpp
    CrashLog.cpp
    Feedback.cpp
    Checklist.cpp
    World.cpp)

# The front panel's font (IBM Plex Sans, SIL OFL 1.1, its licence beside it), the wordmark, and the
# world's 8-bit pictures (our own, from design/zones; resources/world is a copy of what is used).
juce_add_binary_data(ParalluxData SOURCES
    resources/IBMPlexSans-Medium.ttf
    resources/IBMPlexSans-SemiBold.ttf
    resources/IBMPlexSans-Bold.ttf
    resources/IBMPlexSans-OFL.txt
    resources/parallux-wordmark.svg
    resources/world/char_deepsea_x1.png
    resources/world/char_deepsea2_x1.png
    resources/world/char_heaven_x1.png
    resources/world/char_hell_x1.png
    resources/world/char_land_x1.png
    resources/world/char_rot1_x1.png
    resources/world/char_rot2_x1.png
    resources/world/char_rot3_x1.png
    resources/world/char_rot4_x1.png
    resources/world/char_sky2_x1.png
    resources/world/char_sky_x1.png
    resources/world/char_space_x1.png
    resources/world/char_underground_x1.png
    resources/world/char_underwater_x1.png
    resources/world/column_studio_x1.png
    resources/world/column_water_x1.png
    resources/world/npc_angel_0.png
    resources/world/npc_angel_1.png
    resources/world/npc_bird_0.png
    resources/world/npc_bird_1.png
    resources/world/npc_fish_0.png
    resources/world/npc_fish_1.png
    resources/world/npc_sat_0.png
    resources/world/npc_sat_1.png
    resources/world/npc_splash_0.png
    resources/world/npc_splash_1.png
    resources/world/npc_splash_2.png
    resources/world/npc_ufo_0.png
    resources/world/npc_ufo_1.png)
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

# What testers see after the version number (Stage G, D-157); empty for a release.
set(PX_RELEASE_LABEL "beta 3" CACHE STRING "Shown after the version, e.g. \"beta 1\"; empty for a release")
target_compile_definitions(Parallux PUBLIC PX_RELEASE_LABEL="${PX_RELEASE_LABEL}")

# A .pdb beside every Release build, so a crash report's "Parallux.vst3+0x..." can be read as a
# file and line. It is kept with the build, not shipped (D-157).
if(MSVC)
    target_compile_options(Parallux PRIVATE $<$<CONFIG:Release>:/Zi>)
    if(TARGET Parallux_VST3)
        target_link_options(Parallux_VST3 PRIVATE "$<$<CONFIG:Release>:/DEBUG>" "$<$<CONFIG:Release>:/OPT:REF>" "$<$<CONFIG:Release>:/OPT:ICF>")
    endif()
endif()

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
    # And its own .pdb, as the VST3 has (D-177).
    if(MSVC)
        target_link_options(Parallux_CLAP PRIVATE "$<$<CONFIG:Release>:/DEBUG>" "$<$<CONFIG:Release>:/OPT:REF>" "$<$<CONFIG:Release>:/OPT:ICF>")
    endif()
endif()

if(PX_BUILD_TESTS)
    add_subdirectory(tests)
endif()
