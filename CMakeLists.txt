cmake_minimum_required(VERSION 3.22)
project(ModeTrackSidechain VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")

set(JUCE_DIR "" CACHE PATH "Local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATS AU)
endif()
set(AAX_SDK_PATH "" CACHE PATH "Avid AAX SDK (enables AAX)")
if(AAX_SDK_PATH)
    juce_set_aax_sdk_path("${AAX_SDK_PATH}")
    list(APPEND FORMATS AAX)
endif()

juce_add_plugin(ModeTrack
    COMPANY_NAME "ModeTrack"
    PRODUCT_NAME "ModeTrack Sidechain"
    PLUGIN_MANUFACTURER_CODE Mdtk
    PLUGIN_CODE Mtsc
    BUNDLE_ID com.modetrack.sidechain
    FORMATS ${FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Fx Dynamics
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    AAX_CATEGORY AAX_ePlugInCategory_Dynamics)

juce_add_binary_data(ModeTrackAssets SOURCES
    Resources/BarlowSemiCondensed-SemiBold.ttf
    Resources/BarlowSemiCondensed-Bold.ttf
    Resources/BarlowSemiCondensed-BoldItalic.ttf)
set_target_properties(ModeTrackAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_sources(ModeTrack PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(ModeTrack PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(ModeTrack
    PRIVATE ModeTrackAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(MODETRACK_TESTS "Build the test runner" ON)
if(MODETRACK_TESTS)
    add_executable(ModeTrackTests Tests/Tests.cpp)
    target_link_libraries(ModeTrackTests PRIVATE ModeTrack)
    target_include_directories(ModeTrackTests PRIVATE Source $<TARGET_PROPERTY:ModeTrack,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ModeTrackTests PRIVATE $<TARGET_PROPERTY:ModeTrack,COMPILE_DEFINITIONS>)
    enable_testing()
    add_test(NAME ModeTrackTests COMMAND ModeTrackTests)
endif()
