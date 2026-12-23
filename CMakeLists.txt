cmake_minimum_required(VERSION 3.22)

project(PHYSIKA VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
    # Universal binary (Apple Silicon + Intel) unless the user overrides it
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()

option(PHYSIKA_BUILD_PLUGIN   "Build the JUCE plug-in (VST3/AU/Standalone)" ON)
option(PHYSIKA_BUILD_TESTS    "Build the test suites" ON)
option(PHYSIKA_MINIMAL_LINUX  "Linux build without optional system packages (no XRandR/Xinerama/Xcursor/ALSA/JACK headers needed)" OFF)
set(PHYSIKA_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (otherwise JUCE is fetched)")

#==============================================================================
# 1. Framework-independent DSP engine (pure C++17, no dependencies)
add_library(PhysikaDsp STATIC
    Source/dsp/DspCommon.cpp
    Source/dsp/ParamRegistry.cpp
    Source/dsp/Module.cpp
    Source/dsp/ModulationEngine.cpp
    Source/dsp/PhysikaEngine.cpp
    Source/dsp/modules/Doppler.cpp
    Source/dsp/modules/Helmholtz.cpp
    Source/dsp/modules/Larsen.cpp
    Source/dsp/modules/Interference.cpp
    Source/dsp/modules/Dispersion.cpp
    Source/dsp/modules/Diffraction.cpp
    Source/dsp/modules/Refraction.cpp
    Source/dsp/modules/Beating.cpp
    Source/dsp/modules/Absorption.cpp
    Source/dsp/modules/Diffusion.cpp
    Source/dsp/modules/Shockwave.cpp
    Source/dsp/modules/Cavitation.cpp
    Source/dsp/modules/ModuleFactory.cpp)
target_include_directories(PhysikaDsp PUBLIC Source/dsp)
if(MSVC)
    target_compile_options(PhysikaDsp PRIVATE /W4 /fp:fast /D_USE_MATH_DEFINES)
    target_compile_definitions(PhysikaDsp PUBLIC _USE_MATH_DEFINES)
else()
    target_compile_options(PhysikaDsp PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

if(PHYSIKA_BUILD_TESTS)
    enable_testing()
    add_executable(PhysikaDspTests Tests/DspTests.cpp Source/plugin/FactoryPresets.cpp)
    target_link_libraries(PhysikaDspTests PRIVATE PhysikaDsp)
    add_test(NAME dsp COMMAND PhysikaDspTests)
endif()

#==============================================================================
# 2. JUCE plug-in
if(PHYSIKA_BUILD_PLUGIN)
    if(PHYSIKA_JUCE_DIR)
        add_subdirectory(${PHYSIKA_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 8.0.4
            GIT_SHALLOW ON)
        FetchContent_MakeAvailable(JUCE)
    endif()

    set(PHYSIKA_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND PHYSIKA_FORMATS AU)
    endif()

    juce_add_plugin(PHYSIKA
        COMPANY_NAME "Physika Audio"
        COMPANY_WEBSITE "https://example.com"
        BUNDLE_ID "com.physikaaudio.physika"
        PLUGIN_MANUFACTURER_CODE Phyk
        PLUGIN_CODE Phy1
        FORMATS ${PHYSIKA_FORMATS}
        PRODUCT_NAME "PHYSIKA"
        DESCRIPTION "Advanced Acoustic Phenomena Processor"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Fx
        AU_MAIN_TYPE kAudioUnitType_MusicEffect)   # MusicEffect: audio effect that also receives MIDI (MIDI learn) in Logic Pro

    juce_generate_juce_header(PHYSIKA)

    set(PHYSIKA_PLUGIN_SOURCES
        Source/plugin/PluginProcessor.cpp
        Source/plugin/PresetManager.cpp
        Source/plugin/FactoryPresets.cpp
        Source/gui/Theme.cpp
        Source/gui/Widgets.cpp
        Source/gui/ModuleRack.cpp
        Source/gui/Visualizer.cpp
        Source/gui/Panels.cpp
        Source/gui/PluginEditor.cpp)
    target_sources(PHYSIKA PRIVATE ${PHYSIKA_PLUGIN_SOURCES})

    set(PHYSIKA_JUCE_DEFS
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)
    if(PHYSIKA_MINIMAL_LINUX)
        list(APPEND PHYSIKA_JUCE_DEFS JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_ALSA=0 JUCE_JACK=0)
    endif()
    target_compile_definitions(PHYSIKA PUBLIC ${PHYSIKA_JUCE_DEFS})

    target_link_libraries(PHYSIKA
        PRIVATE
            PhysikaDsp
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    #--------------------------------------------------------------------------
    # 3. Integration tests of the plug-in layer (parameters, presets, state, GUI)
    if(PHYSIKA_BUILD_TESTS)
        juce_add_console_app(PhysikaPluginTests PRODUCT_NAME "PhysikaPluginTests")
        juce_generate_juce_header(PhysikaPluginTests)
        target_sources(PhysikaPluginTests PRIVATE Tests/PluginTests.cpp ${PHYSIKA_PLUGIN_SOURCES})
        target_compile_definitions(PhysikaPluginTests PRIVATE ${PHYSIKA_JUCE_DEFS}
            JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_Name="PHYSIKA"
            JUCE_UNIT_TESTS=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_PLUGINHOST_VST3=1)
        target_link_libraries(PhysikaPluginTests PRIVATE PhysikaDsp juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra
                              juce::juce_recommended_config_flags)
        add_test(NAME plugin COMMAND PhysikaPluginTests)
    endif()
endif()
