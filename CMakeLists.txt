cmake_minimum_required(VERSION 3.22)

project(CumbreMaximizer VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Descarga JUCE automáticamente la primera vez (necesita internet y git).
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.9
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(CumbreMaximizer
    COMPANY_NAME              "Cumbre Audio"
    PRODUCT_NAME              "Cumbre Maximizer"
    PLUGIN_MANUFACTURER_CODE  Cmbr
    PLUGIN_CODE               Cmx1
    FORMATS                   VST3 Standalone      # Standalone = programa para probar sin DAW
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    VST3_CATEGORIES           Fx Dynamics Mastering
    COPY_PLUGIN_AFTER_BUILD   FALSE)

target_sources(CumbreMaximizer PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(CumbreMaximizer PRIVATE Source)

target_compile_definitions(CumbreMaximizer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

if(MSVC)
    target_compile_options(CumbreMaximizer PRIVATE /utf-8)
endif()

target_link_libraries(CumbreMaximizer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Pruebas del DSP (opcional): cmake --build build --target test_dsp
add_executable(test_dsp EXCLUDE_FROM_ALL tests/test_dsp.cpp)
target_include_directories(test_dsp PRIVATE Source)
if(MSVC)
    target_compile_options(test_dsp PRIVATE /utf-8)
endif()
