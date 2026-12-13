cmake_minimum_required(VERSION 3.22)
project(Rewind VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)

if(DEFINED JUCE_LOCAL_DIR)
    add_subdirectory(${JUCE_LOCAL_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Rewind
    COMPANY_NAME "Smitesh"
    PLUGIN_MANUFACTURER_CODE Smtk
    PLUGIN_CODE Rwnd
    FORMATS VST3
    PRODUCT_NAME "Rewind"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument Sampler
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(Rewind)
target_sources(Rewind PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(Rewind PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=1)
target_link_libraries(Rewind
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
