cmake_minimum_required(VERSION 3.22)

# Mac: Apple シリコンと Intel の両方で動くものを作る（ほかの環境では使われない）。project より先に決める
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS the plug-in runs on")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Mac CPU types to build for")

project(Diapason VERSION 1.1.1) # Diapason は開発の名前。製品名は AD-6（PRODUCT_NAME）

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Visual C++ のランタイムを中に組み込む（MSVCP140.dll などが入っていない PC でも動くように）。JUCE より先に決める
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_subdirectory(external/JUCE)

# Logic Pro と GarageBand は VST3 を読めないので、Mac では AU も作る
set(DIAPASON_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND DIAPASON_FORMATS AU)
endif()

juce_add_plugin(Diapason
    COMPANY_NAME "Etudes ouvertes" # DAW が化けないよう、アクセントなしの英字（Radio Gaya と同じ）
    BUNDLE_ID "com.etudesouvertes.AD6"
    PLUGIN_MANUFACTURER_CODE Tyos # Études ouvertes の作品で共通
    PLUGIN_CODE Dpsn
    FORMATS ${DIAPASON_FORMATS}
    PRODUCT_NAME "AD-6" # DAW では「AD-6 (Etudes ouvertes)」と出る。正式名は「Études ouvertes AD-6」
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE
    # Standalone のアイコン（Études ouvertes のロゴ。AGPLv3 の対象外、Resources/Icons/README.md）
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Icons/etudesouvertes-dark.svg"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Icons/etudesouvertes-dark.svg")

# About の画面のロゴ
juce_add_binary_data(DiapasonBrand
    HEADER_NAME BrandData.h
    NAMESPACE BrandData
    SOURCES Resources/Icons/etudesouvertes-mark-white.svg)
target_link_libraries(Diapason PUBLIC DiapasonBrand)

target_sources(Diapason
    PRIVATE
        Source/PluginProcessor.cpp
        Source/FMVoice.cpp
        Source/PluginEditor.cpp)

# JUCE に入っている音声ファイルと画像の読み書きのうち、使わないもの（FLAC・Ogg Vorbis・Opus・MP3・WebP など）は外す。
# 配布物に入る外の部品が減り、ライセンス表記（Packaging/THIRD-PARTY-header.txt）も短くなる
target_compile_definitions(Diapason
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_FLAC=0
        JUCE_USE_OGGVORBIS=0
        JUCE_USE_OPUS=0
        JUCE_USE_MP3AUDIOFORMAT=0
        JUCE_USE_WINDOWS_MEDIA_FORMAT=0
        JUCE_USE_WEBP=0)

if(MSVC)
    target_compile_options(Diapason PRIVATE /utf-8)
endif()

# 同梱の音色（Voices/Factory/*.hfm）をプラグインに埋め込む。起動時に Documents の Voices\Factory へ書き出す
file(GLOB DIAPASON_FACTORY_VOICES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Voices/Factory/*.hfm")
if(DIAPASON_FACTORY_VOICES)
    juce_add_binary_data(DiapasonFactoryVoices
        HEADER_NAME FactoryVoicesData.h
        NAMESPACE FactoryVoicesData
        SOURCES ${DIAPASON_FACTORY_VOICES})
    target_link_libraries(Diapason PUBLIC DiapasonFactoryVoices)
    target_compile_definitions(Diapason PUBLIC DIAPASON_HAS_FACTORY_VOICES=1)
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
    add_executable(DiapasonRender tools/RenderPresets.cpp tools/RealtimeTest.cpp tools/AllocationWatch.cpp)
    target_link_libraries(DiapasonRender PRIVATE Diapason juce::juce_audio_formats)
    if(MSVC)
        target_compile_options(DiapasonRender PRIVATE /utf-8)
        # --realtime が、見つけた所を関数の名前で示せるように PDB を作る
        target_link_options(DiapasonRender PRIVATE /DEBUG /OPT:REF /OPT:NOICF)
    endif()
endif()
