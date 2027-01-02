cmake_minimum_required(VERSION 3.22)

# Mac: Apple シリコンと Intel の両方で動くものを作る（ほかの環境では使われない）。project より先に決める
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS the plug-in runs on")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Mac CPU types to build for")

project(RN64 VERSION 1.0.1) # 製品名は RN-64（PRODUCT_NAME）。Resonant Network ＋ 64 パッド

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Visual C++ のランタイムを中に組み込む（MSVCP140.dll などが入っていない PC でも動くように）。JUCE より先に決める
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# 音源の単体テスト（JUCE を使わない）。NaN・安定性・共鳴・音程・速度を確かめ、試聴用の WAV を書き出す
add_executable(RN64EngineTest tests/EngineTest.cpp)
target_include_directories(RN64EngineTest PRIVATE Source)
if(MSVC)
    target_compile_options(RN64EngineTest PRIVATE /utf-8 /W4 /arch:AVX2)
endif()
enable_testing()
add_test(NAME engine COMMAND RN64EngineTest)

option(RN64_BUILD_PLUGIN "Build the VST3 and Standalone plugin" ON)
if(NOT RN64_BUILD_PLUGIN)
    return()
endif()

add_subdirectory(external/JUCE)

# Logic Pro と GarageBand は VST3 を読めないので、Mac では AU も作る
set(RN64_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND RN64_FORMATS AU)
endif()

juce_add_plugin(RN64
    COMPANY_NAME "Etudes ouvertes" # DAW が化けないよう、アクセントなしの英字（AD-6・DF-8・BZ-16 と同じ）
    BUNDLE_ID "com.etudesouvertes.RN64"
    PLUGIN_MANUFACTURER_CODE Tyos # Études ouvertes の作品で共通
    PLUGIN_CODE Rn64
    FORMATS ${RN64_FORMATS}
    PRODUCT_NAME "RN-64" # DAW では「RN-64 (Etudes ouvertes)」と出る。正式名は「Études ouvertes RN-64」
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Icons/etudesouvertes-dark.svg"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Icons/etudesouvertes-dark.svg")

# About の画面のロゴ
juce_add_binary_data(RN64Brand
    HEADER_NAME BrandData.h
    NAMESPACE BrandData
    SOURCES Resources/Icons/etudesouvertes-mark-white.svg)
target_link_libraries(RN64 PUBLIC RN64Brand)

target_sources(RN64 PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)

target_compile_definitions(RN64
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
    target_compile_options(RN64 PRIVATE /utf-8 /arch:AVX2)
endif()

# Windows だけ（Mac は AVX2 を使わない。Source/Simd.h）: AVX2 のない CPU で落ちる前に止める。AVX2 なしで組むため、本体ではなく VST3・Standalone の側に入れる（BZ-16 と同じ）
target_sources(RN64_VST3 PRIVATE Source/CpuCheck.cpp)
target_sources(RN64_Standalone PRIVATE Source/CpuCheck.cpp)
target_compile_definitions(RN64_Standalone PRIVATE RN64_CPUCHECK_DIALOG)
if(MSVC)
    set_source_files_properties(Source/CpuCheck.cpp PROPERTIES COMPILE_OPTIONS "/utf-8")
endif()

target_link_libraries(RN64
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# プラグイン本体を DAW なしで動かす検査（MIDI・状態の保存・画面）
add_executable(RN64PluginTest tests/PluginTest.cpp)
target_include_directories(RN64PluginTest PRIVATE Source $<TARGET_PROPERTY:RN64,INCLUDE_DIRECTORIES>)
target_compile_definitions(RN64PluginTest PRIVATE $<TARGET_PROPERTY:RN64,COMPILE_DEFINITIONS>)
target_link_libraries(RN64PluginTest PRIVATE RN64)
if(MSVC)
    target_compile_options(RN64PluginTest PRIVATE /utf-8 /arch:AVX2)
endif()
add_test(NAME plugin COMMAND RN64PluginTest)

# 音のスレッドで安心して動くかどうかの検査（メモリの確保・解放。--load で負荷を測る）
add_executable(RN64RealtimeTest tests/RealtimeTest.cpp tests/AllocationWatch.cpp)
target_include_directories(RN64RealtimeTest PRIVATE Source $<TARGET_PROPERTY:RN64,INCLUDE_DIRECTORIES>)
target_compile_definitions(RN64RealtimeTest PRIVATE $<TARGET_PROPERTY:RN64,COMPILE_DEFINITIONS>)
target_link_libraries(RN64RealtimeTest PRIVATE RN64)
if(MSVC)
    target_compile_options(RN64RealtimeTest PRIVATE /utf-8 /arch:AVX2 /Zi)
    target_link_options(RN64RealtimeTest PRIVATE /DEBUG /OPT:REF /OPT:ICF)  # 見つけた場所を関数の名前で出すため
endif()
add_test(NAME realtime COMMAND RN64RealtimeTest)

# 紹介動画の書き出し (本物の音源と画面を台本どおりに動かす)。tools/make_promo.py から使う
add_executable(RN64PromoRender EXCLUDE_FROM_ALL tools/PromoRender.cpp)
target_include_directories(RN64PromoRender PRIVATE Source $<TARGET_PROPERTY:RN64,INCLUDE_DIRECTORIES>)
target_compile_definitions(RN64PromoRender PRIVATE $<TARGET_PROPERTY:RN64,COMPILE_DEFINITIONS>)
target_link_libraries(RN64PromoRender PRIVATE RN64)
if(MSVC)
    target_compile_options(RN64PromoRender PRIVATE /utf-8 /arch:AVX2 /bigobj /wd4100 /wd4244)
endif()

# マニュアルの図と、つまみ・パッドの一覧を、本物の画面と音源から作る: RN64ManualShots docs/manual
add_executable(RN64ManualShots EXCLUDE_FROM_ALL tools/ManualShots.cpp)
target_include_directories(RN64ManualShots PRIVATE Source $<TARGET_PROPERTY:RN64,INCLUDE_DIRECTORIES>)
target_compile_definitions(RN64ManualShots PRIVATE $<TARGET_PROPERTY:RN64,COMPILE_DEFINITIONS>)
target_link_libraries(RN64ManualShots PRIVATE RN64)
if(MSVC)
    target_compile_options(RN64ManualShots PRIVATE /utf-8 /arch:AVX2)
endif()
