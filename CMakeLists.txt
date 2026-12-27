cmake_minimum_required(VERSION 3.22)

project(ThrowFX VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ThrowFX
    COMPANY_NAME "ThrowFX"
    PLUGIN_MANUFACTURER_CODE ThFx
    PLUGIN_CODE Thfx
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS VST3 Standalone
    PRODUCT_NAME "ThrowFX"
    VST3_CATEGORIES "Fx" "Delay" "Reverb"
)

target_sources(ThrowFX
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/Engine/FXProcessor.cpp
        Source/Engine/FXProcessor.h
        Source/Engine/OfflineRenderer.cpp
        Source/Engine/OfflineRenderer.h
        Source/Engine/RingBufferCapture.h
        Source/UI/ThrowFXLookAndFeel.h
        Source/UI/WaveformDisplay.cpp
        Source/UI/WaveformDisplay.h
)

target_compile_definitions(ThrowFX
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

if (MSVC)
    target_compile_options(ThrowFX PRIVATE /utf-8)
endif()

target_link_libraries(ThrowFX
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
