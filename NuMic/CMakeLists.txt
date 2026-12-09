cmake_minimum_required(VERSION 3.22)
project(NuMic VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE location. Preferred: beside this project (../JUCE), the layout the
# Windows workflow uses (JUCE 8.0.4 cloned next to the NuMic folder). In the
# NuWorld dev tree the shared JUCE 8.0.4 checkout lives at the absolute path
# below, so fall back to it when ../JUCE is absent. Override: -DJUCE_DIR=...
set(_NUMIC_DEFAULT_JUCE "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE")
if(NOT EXISTS "${_NUMIC_DEFAULT_JUCE}/CMakeLists.txt")
    set(_NUMIC_DEFAULT_JUCE "/home/hatch/workspace/pro-tools-plugin-src/JUCE")
endif()
set(JUCE_DIR "${_NUMIC_DEFAULT_JUCE}" CACHE PATH "Path to JUCE")
add_subdirectory(${JUCE_DIR} JUCE)

set(NUMIC_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NUMIC_FORMATS AU)
endif()

# Cross-compile guard (same pattern as NuVox): skip the VST3 auto-manifest
# when the helper binary cannot run on the build host.
set(NUMIC_VST3_MANIFEST_ARG "")
if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL CMAKE_SYSTEM_NAME)
    set(NUMIC_VST3_MANIFEST_ARG VST3_AUTO_MANIFEST FALSE)
endif()

juce_add_plugin(NuMic
    ${NUMIC_VST3_MANIFEST_ARG}
    VERSION 1.1.0
    COMPANY_NAME "NuWorld Inc"
    COMPANY_WEBSITE ""
    PLUGIN_MANUFACTURER_CODE NuWo
    PLUGIN_CODE NuMc
    FORMATS ${NUMIC_FORMATS}
    PRODUCT_NAME "NuMic"
    DESCRIPTION "Microphone modeling with preamp, filters and stereo width"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx")

juce_generate_juce_header(NuMic)

# Approved face artwork (Design's assets, integrated as-is — see
# face-assets/SPEC.md). BinaryData namespace supplies the PNG bytes to
# PluginEditor.cpp; build plumbing only, no DSP involvement.
juce_add_binary_data(NuMicAssets SOURCES
    Assets/mic-nu47.png
    Assets/mic-nu800.png
    Assets/mic-nu251.png
    Assets/mic-nu87.png
    Assets/mic-nu67.png
    Assets/mic-nu149.png
    Assets/mic-nu12.png
    Assets/mic-nu5047.png
    Assets/knob-silver.png
    Assets/knob-gold.png
    Assets/width-cloud-full.png
    Assets/width-cloud-oval.png)

target_sources(NuMic PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(NuMic PRIVATE Source)

if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(NuMic PRIVATE -include cstring)
endif()

target_compile_definitions(NuMic PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(NuMic PRIVATE
    NuMicAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Duke's verification harness: instantiates the real processor headless and
# checks the spec assertions (see Tests/TestMain.cpp header).
juce_add_console_app(NuMicTest PRODUCT_NAME "NuMicTest")
juce_generate_juce_header(NuMicTest)
target_sources(NuMicTest PRIVATE Tests/TestMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuMicTest PRIVATE Source)
target_compile_definitions(NuMicTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuMicTest PRIVATE
    NuMicAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# ---------------------------------------------------------------------------
# Offline WAV renderer used for the demo renders on the real test vocal.
juce_add_console_app(NuMicRender PRODUCT_NAME "NuMicRender")
juce_generate_juce_header(NuMicRender)
target_sources(NuMicRender PRIVATE Tests/RenderMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuMicRender PRIVATE Source)
target_compile_definitions(NuMicRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuMicRender PRIVATE
    NuMicAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# TEMPORARY face-render harness (Victor, clean-v2 re-render) — not shipped.
juce_add_console_app(NuMicFaceRender PRODUCT_NAME "NuMicFaceRender")
juce_generate_juce_header(NuMicFaceRender)
target_sources(NuMicFaceRender PRIVATE Tests/FaceRenderMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuMicFaceRender PRIVATE Source)
target_compile_definitions(NuMicFaceRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(NuMicFaceRender PRIVATE
    NuMicAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# ---------------------------------------------------------------------------
# Live Response (Dec 8): analyzer honesty/accuracy suite + live face
# motion-proof harness. Dev-only targets, same pattern as NuMicTest.
juce_add_console_app(NuMicAnalyzerTest PRODUCT_NAME "NuMicAnalyzerTest")
juce_generate_juce_header(NuMicAnalyzerTest)
target_sources(NuMicAnalyzerTest PRIVATE Tests/AnalyzerTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuMicAnalyzerTest PRIVATE Source)
target_compile_definitions(NuMicAnalyzerTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NuMicAnalyzerTest PRIVATE
    NuMicAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

juce_add_console_app(NuMicLiveFaceShot PRODUCT_NAME "NuMicLiveFaceShot")
juce_generate_juce_header(NuMicLiveFaceShot)
target_sources(NuMicLiveFaceShot PRIVATE Tests/LiveFaceShot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuMicLiveFaceShot PRIVATE Source)
target_compile_definitions(NuMicLiveFaceShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(NuMicLiveFaceShot PRIVATE
    NuMicAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)

juce_add_console_app(NuMicKnobSwapShot PRODUCT_NAME "NuMicKnobSwapShot")
juce_generate_juce_header(NuMicKnobSwapShot)
target_sources(NuMicKnobSwapShot PRIVATE Tests/KnobSwapShot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(NuMicKnobSwapShot PRIVATE Source)
target_compile_definitions(NuMicKnobSwapShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(NuMicKnobSwapShot PRIVATE
    NuMicAssets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_recommended_config_flags)
