cmake_minimum_required(VERSION 3.22)
project(X9Compressor VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: link the C++ runtime statically so the .exe / .vst3 run without
# the Visual C++ Redistributable installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# To build against a JUCE checkout you already have:
#   cmake -B build -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(X9Compressor
    COMPANY_NAME "Decu"
    PLUGIN_MANUFACTURER_CODE Decu
    PLUGIN_CODE X9cp
    PRODUCT_NAME "X-9 Bass Synth Compressor"
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Dynamics
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(X9Compressor PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/Parameters.h
    Source/X9Engine.h
    Source/PresetManager.cpp
    Source/PresetManager.h
    Source/FactoryPresets.h
    Source/UI/Theme.cpp
    Source/UI/Theme.h
    Source/UI/Widgets.cpp
    Source/UI/Widgets.h
    Source/UI/Panels.cpp
    Source/UI/Panels.h)

# Embedded fonts (SIL OFL 1.1 - see Resources/Fonts), the same as Bassline YF-21
juce_add_binary_data(X9Fonts SOURCES
    Resources/Fonts/DecuDisplay-Bold.ttf
    Resources/Fonts/DecuDisplay-Black.ttf
    Resources/Fonts/ShareTechMono-Regular.ttf)

target_compile_definitions(X9Compressor PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

# Linux: ALSA (default) plus JACK for the Standalone's audio device list.
option(X9_HEADLESS_TEST_BUILD "Build without ALSA/JACK and optional X11 extensions (CI/test machines only)" OFF)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(X9_HEADLESS_TEST_BUILD)
        target_compile_definitions(X9Compressor PUBLIC JUCE_ALSA=0 JUCE_JACK=0
            JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0)
    else()
        target_compile_definitions(X9Compressor PUBLIC JUCE_ALSA=1 JUCE_JACK=1)
    endif()
endif()

target_link_libraries(X9Compressor
    PRIVATE juce::juce_audio_utils
            juce::juce_dsp
            X9Fonts
    PUBLIC  juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

# Optional tests: presets, state, sidechain, bypass, MIDI CC learn + editor screenshots.
#   cmake -B build -DX9_BUILD_TESTS=ON && cmake --build build --target X9Tests
option(X9_BUILD_TESTS "Build the plugin test programs" OFF)
if(X9_BUILD_TESTS)
    juce_add_console_app(X9Tests PRODUCT_NAME "X9Tests")
    get_target_property(x9_sources X9Compressor SOURCES)
    target_sources(X9Tests PRIVATE Tests/plugin_tests.cpp ${x9_sources})
    target_include_directories(X9Tests PRIVATE Source)
    target_compile_definitions(X9Tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    if(X9_HEADLESS_TEST_BUILD)
        target_compile_definitions(X9Tests PRIVATE JUCE_ALSA=0 JUCE_JACK=0
            JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0)
    endif()
    target_link_libraries(X9Tests PRIVATE juce::juce_audio_utils juce::juce_dsp X9Fonts
                                          juce::juce_recommended_config_flags)

    juce_add_console_app(X9HostTest PRODUCT_NAME "X9HostTest")
    target_sources(X9HostTest PRIVATE Tests/vst3_host_test.cpp)
    target_compile_definitions(X9HostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    if(X9_HEADLESS_TEST_BUILD)
        target_compile_definitions(X9HostTest PRIVATE JUCE_ALSA=0 JUCE_JACK=0
            JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0)
    endif()
    target_link_libraries(X9HostTest PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
endif()
