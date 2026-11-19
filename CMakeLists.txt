cmake_minimum_required(VERSION 3.22)
project(AnalogFM VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(external/JUCE)

juce_add_plugin(AnalogFM
    COMPANY_NAME "AnalogFM"
    PLUGIN_MANUFACTURER_CODE Afmd
    PLUGIN_CODE Afm1
    FORMATS VST3 Standalone
    PRODUCT_NAME "AnalogFM"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

target_sources(AnalogFM
    PRIVATE
        Source/PluginProcessor.cpp
        Source/FMVoice.cpp
        Source/PluginEditor.cpp)

target_compile_definitions(AnalogFM
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

if(MSVC)
    target_compile_options(AnalogFM PRIVATE /utf-8)
endif()

target_link_libraries(AnalogFM
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# 確認用: 全プリセットをオフラインで鳴らしてWAVに書き出すツール
option(ANALOGFM_BUILD_TOOLS "Build offline render tool" ON)
if(ANALOGFM_BUILD_TOOLS)
    add_executable(AnalogFMRender tools/RenderPresets.cpp)
    target_link_libraries(AnalogFMRender PRIVATE AnalogFM juce::juce_audio_formats)
    if(MSVC)
        target_compile_options(AnalogFMRender PRIVATE /utf-8)
    endif()
endif()
