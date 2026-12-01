cmake_minimum_required(VERSION 3.22)

project(OblakoZvuka VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(OblakoZvuka
    COMPANY_NAME "OblakoZvuka"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE ObZv
    PLUGIN_CODE OzAi
    FORMATS VST3 Standalone
    PRODUCT_NAME "OblakoZvuka"
)

juce_add_binary_data(OblakoZvukaAssets
    SOURCES
        ui/index.html
)

target_sources(OblakoZvuka
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
)

target_compile_definitions(OblakoZvuka
    PUBLIC
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
)

if(WIN32 AND DEFINED WEBVIEW2_DIR)
    target_include_directories(OblakoZvuka PRIVATE "${WEBVIEW2_DIR}/build/native/include")
    target_link_libraries(OblakoZvuka PRIVATE "${WEBVIEW2_DIR}/build/native/x64/WebView2LoaderStatic.lib")
endif()

target_link_libraries(OblakoZvuka
    PRIVATE
        OblakoZvukaAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
