cmake_minimum_required(VERSION 3.22)

project(BoombapBus VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

# JUCE: usa una copia local (carpeta JUCE junto a este archivo) o la descarga automaticamente.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Formatos a compilar. AU solo existe en macOS.
set(BB_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BB_FORMATS AU)
endif()

juce_add_plugin(BoombapBus
    COMPANY_NAME "Boombap Audio"
    BUNDLE_ID "com.boombapaudio.boombapbus"
    PLUGIN_MANUFACTURER_CODE Bmbp
    PLUGIN_CODE BbBs
    FORMATS ${BB_FORMATS}
    PRODUCT_NAME "Boombap Bus"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Dynamics
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(BoombapBusAssets SOURCES
    Resources/background.jpg
    Resources/meter_lit.png
    Resources/led0.png
    Resources/led1.png
    Resources/led2.png)

target_sources(BoombapBus PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(BoombapBus PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(BoombapBus
    PRIVATE
        BoombapBusAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
