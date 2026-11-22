cmake_minimum_required(VERSION 3.22)
project(Diapason VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(external/JUCE)

juce_add_plugin(Diapason
    COMPANY_NAME "Etudes ouvertes" # DAW が化けないよう、アクセントなしの英字（Radio Gaya と同じ）
    BUNDLE_ID "com.etudesouvertes.Diapason"
    PLUGIN_MANUFACTURER_CODE Tyos # Études ouvertes の作品で共通
    PLUGIN_CODE Dpsn
    FORMATS VST3 Standalone
    PRODUCT_NAME "Diapason"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

target_sources(Diapason
    PRIVATE
        Source/PluginProcessor.cpp
        Source/FMVoice.cpp
        Source/PluginEditor.cpp)

target_compile_definitions(Diapason
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

if(MSVC)
    target_compile_options(Diapason PRIVATE /utf-8)
endif()

target_link_libraries(Diapason
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# 確認用: 全プリセットをオフラインで鳴らしてWAVに書き出すツール
option(DIAPASON_BUILD_TOOLS "Build offline render tool" ON)
if(DIAPASON_BUILD_TOOLS)
    add_executable(DiapasonRender tools/RenderPresets.cpp)
    target_link_libraries(DiapasonRender PRIVATE Diapason juce::juce_audio_formats)
    if(MSVC)
        target_compile_options(DiapasonRender PRIVATE /utf-8)
    endif()
endif()
