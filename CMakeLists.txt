cmake_minimum_required(VERSION 3.22)

project(BattleDJ_Turntable_VST3_v2 VERSION 2.0.0 LANGUAGES C CXX)

#-------------------------------------------------------------------------------
# Toolchain settings
#-------------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

#-------------------------------------------------------------------------------
# JUCE 8.0.15 (stable tag, shallow clone via FetchContent)
#-------------------------------------------------------------------------------
include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)

FetchContent_MakeAvailable(JUCE)

#-------------------------------------------------------------------------------
# BattleDJ Turntable v2 (VST3 + Standalone)
#-------------------------------------------------------------------------------
juce_add_plugin(BattleDJ_Turntable_v2
    PRODUCT_NAME                "BattleDJ Turntable v2"
    PLUGIN_NAME                 "BattleDJ Turntable v2"
    COMPANY_NAME                "HaedamAudio"
    COMPANY_WEBSITE             "https://github.com/haedamaudio"
    COMPANY_EMAIL               ""
    BUNDLE_ID                   "com.haedamaudio.battledjturntable.v2"
    PLUGIN_MANUFACTURER_CODE    HdAm
    PLUGIN_CODE                 Bdv2
    VERSION                     2.0.0
    DESCRIPTION                 "2-Deck battle turntable scratch plugin: Deck A groove (HPF sweep, beat mute/duck, 240 ms tape brake) + Deck B Hermite scratch (live capture or loaded WAV/AIFF/FLAC/MP3, 8 hot cues C1-C8 on MIDI 36-43, JSON blueprint import, 1/8 echo-out), 6 factory presets"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx
    FORMATS                     VST3 Standalone
)

target_sources(BattleDJ_Turntable_v2
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
)

target_include_directories(BattleDJ_Turntable_v2
    PRIVATE
        Source
)

target_compile_definitions(BattleDJ_Turntable_v2
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_MODAL_LOOPS_PERMITTED=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1
)

target_link_libraries(BattleDJ_Turntable_v2
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# Make the Standalone the default startup project in Visual Studio
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT BattleDJ_Turntable_v2_Standalone)
