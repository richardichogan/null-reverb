cmake_minimum_required(VERSION 3.15)

project(NullReverb VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)

# JUCE Setup
add_subdirectory(JUCE)

# Plugin Configuration
juce_add_plugin(NullReverb
    COMPANY_NAME "Null Invocation"
    PLUGIN_MANUFACTURER_CODE NulI
    PLUGIN_CODE AmBl
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Null Reverb"
    BUNDLE_ID "com.nullinvocation.ambientbloom"
    
    # Resources
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/logo.png"
)

juce_add_binary_data(NullFonts
    HEADER_NAME NullFonts.h
    NAMESPACE NullFonts
    SOURCES
        Source/look/fonts/HankenLight.ttf
        Source/look/fonts/HankenRegular.ttf
        Source/look/fonts/HankenMedium.ttf
)

# Source Files
target_sources(NullReverb
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        
        Source/look/BlackGlass.h
        Source/dsp/SpectralBlur.h
        Source/dsp/SpectralBlur.cpp
)

# JUCE Modules
target_compile_definitions(NullReverb
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(NullReverb
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        NullFonts
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Post-build: Install to system folders
if(APPLE)
    install(TARGETS NullReverb_AU
        COMPONENT AU
        DESTINATION "$ENV{HOME}/Library/Audio/Plug-Ins/Components")
    
    install(TARGETS NullReverb_VST3
        COMPONENT VST3
        DESTINATION "$ENV{HOME}/Library/Audio/Plug-Ins/VST3")
endif()

add_executable(SpectralBlurTest
    tests/SpectralBlurTest.cpp
    Source/dsp/SpectralBlur.cpp)

target_include_directories(SpectralBlurTest PRIVATE Source)

target_link_libraries(SpectralBlurTest
    PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_basics
        juce::juce_core)

target_compile_definitions(SpectralBlurTest
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
