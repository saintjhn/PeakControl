cmake_minimum_required(VERSION 3.22)
project(PeakControl VERSION 0.2.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT DEFINED JUCE_DIR)
    set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
endif()
add_subdirectory("${JUCE_DIR}" JUCE)

set(generate_manifest TRUE)
if(CMAKE_CROSSCOMPILING)
    set(generate_manifest FALSE)
endif()

juce_add_plugin(PeakControl_VST3
    PRODUCT_NAME PeakControl
    BUNDLE_ID com.peakcontrolaudio.peakcontrol
    COMPANY_NAME "PeakControl Audio"
    PLUGIN_MANUFACTURER_CODE PkAu
    PLUGIN_CODE PkCt
    FORMATS VST3
    VST3_AUTO_MANIFEST ${generate_manifest})

juce_generate_juce_header(PeakControl_VST3)
target_sources(PeakControl_VST3 PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(PeakControl_VST3 PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(PeakControl_VST3 PRIVATE juce::juce_audio_processors juce::juce_dsp)
