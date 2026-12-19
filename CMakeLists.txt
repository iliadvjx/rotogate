cmake_minimum_required(VERSION 3.22)

project(RotoGate VERSION 0.1.0 LANGUAGES C CXX)

set(PLUGIN_NAME "RotoGate" CACHE STRING "Plugin product name")
set(COMPANY_NAME "RotoGate Audio" CACHE STRING "Company name")

option(ROTOGATE_BUILD_PLUGIN "Build VST3 plugin target (requires JUCE-supported compiler: MSVC 2022 / clang-cl / GCC Linux / Clang macOS)" ON)
option(ROTOGATE_BUILD_TESTS "Build Catch2 test suite" ON)
option(ROTOGATE_BUILD_RENDER "Build offline CLI renderer" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Never use /fp:fast — keep /fp:precise for correct NaN/denormal handling.
if(MSVC)
    add_compile_options(/W4 /fp:precise /Zc:__cplusplus)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

include(FetchContent)

# Pinned exact tags (verified against upstream GitHub remotes).
set(JUCE_GIT_TAG "8.0.18-security")
set(CATCH2_GIT_TAG "v3.16.1")

if(ROTOGATE_BUILD_PLUGIN)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${JUCE_GIT_TAG}
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

if(ROTOGATE_BUILD_TESTS)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        ${CATCH2_GIT_TAG}
        GIT_SHALLOW    TRUE
    )
endif()

# ---- rotogate_core static library (pure portable C++20 DSP, zero plugin/GUI deps) ----
add_library(rotogate_core STATIC
    src/core/ParamDefs.cpp
    src/core/Rotor.cpp
    src/core/LeslieEngine.cpp
    src/core/FarfisaEngine.cpp
    src/core/Euclid.cpp
    src/core/Sequencer.cpp
    src/core/LfoGate.cpp
    src/core/ThresholdGate.cpp
    src/core/GateEngine.cpp
    src/core/RotoGateEngine.cpp
    src/core/Presets.cpp
)

target_include_directories(rotogate_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# ---- Plugin (VST3 via JUCE 8) ----
if(ROTOGATE_BUILD_PLUGIN)
    juce_add_plugin(RotoGate
        FORMATS VST3
        PRODUCT_NAME "${PLUGIN_NAME}"
        COMPANY_NAME "${COMPANY_NAME}"
        PLUGIN_MANUFACTURER_CODE Rtgt
        PLUGIN_CODE Rg01
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES "Fx Modulation"
        COPY_PLUGIN_AFTER_BUILD FALSE
    )

    target_sources(RotoGate PRIVATE
        src/plugin/ParameterLayout.cpp
        src/plugin/PluginProcessor.cpp
        src/plugin/PluginEditor.cpp
        src/plugin/StepGrid.cpp
    )

    target_link_libraries(RotoGate PRIVATE
        rotogate_core
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
        juce::juce_dsp
        PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )

    target_compile_definitions(RotoGate PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
    )
endif()

# ---- Offline renderer CLI (pure portable C++20) ----
if(ROTOGATE_BUILD_RENDER)
    add_executable(rotogate_render
        tools/render/main.cpp
        tools/render/Synth.cpp
        tools/render/Wav.cpp
    )
    target_include_directories(rotogate_render PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/render
    )
    target_link_libraries(rotogate_render PRIVATE
        rotogate_core
    )
endif()

# ---- Catch2 tests ----
if(ROTOGATE_BUILD_TESTS)
    enable_testing()
    FetchContent_MakeAvailable(Catch2)

    add_executable(rotogate_tests
        tests/TestCore.cpp
        tests/TestLeslie.cpp
        tests/TestGate.cpp
        tests/TestChain.cpp
        tests/TestFarfisa.cpp
        tests/TestPerf.cpp
    )

    target_include_directories(rotogate_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/tests
    )

    target_link_libraries(rotogate_tests PRIVATE
        rotogate_core
        Catch2::Catch2WithMain
    )

    if(ROTOGATE_BUILD_PLUGIN)
        target_compile_definitions(rotogate_tests PRIVATE
            ROTOGATE_HAS_PLUGIN=1
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
        )
        target_link_libraries(rotogate_tests PRIVATE
            RotoGate
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_gui_basics
            juce::juce_dsp
        )
        target_sources(rotogate_tests PRIVATE tests/TestPluginState.cpp)
    endif()

    include(CTest)
    include(Catch)
    catch_discover_tests(rotogate_tests)
endif()
