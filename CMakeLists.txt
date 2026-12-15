cmake_minimum_required(VERSION 3.22)
project(DsampleLibrary VERSION 1.0.0 LANGUAGES C CXX)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(DsampleLibrary
    COMPANY_NAME "DsampleLibrary"
    BUNDLE_ID "com.dsamplelibrary.instrument"
    PLUGIN_MANUFACTURER_CODE Dsam
    PLUGIN_CODE Ds20
    FORMATS VST3 Standalone
    PRODUCT_NAME "DsampleLibrary"
    DESCRIPTION "20-slot sample library and performance sampler"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(DsampleLibrary)
target_sources(DsampleLibrary PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/GrainEngine.cpp)
target_compile_features(DsampleLibrary PRIVATE cxx_std_17)
target_compile_definitions(DsampleLibrary PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(DsampleLibrary PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)
