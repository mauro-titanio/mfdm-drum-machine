cmake_minimum_required(VERSION 3.22)

project(MFDM VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS deployment version")
endif()

include(FetchContent)

# ------------------------------------------------------------------------------
# Fetch JUCE 9.0.6
# ------------------------------------------------------------------------------
FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.6
    GIT_SHALLOW    TRUE
)

# ------------------------------------------------------------------------------
# Fetch Ableton Link 4.1.1 (with asio-standalone submodule only)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    ableton_link
    GIT_REPOSITORY https://github.com/Ableton/link.git
    GIT_TAG        Link-4.1.1
    GIT_SHALLOW    TRUE
    GIT_SUBMODULES "modules/asio-standalone"
    SOURCE_SUBDIR  include
)

FetchContent_MakeAvailable(juce ableton_link)

include(${ableton_link_SOURCE_DIR}/cmake_include/ConfigureAbletonLink.cmake)
ConfigureAbletonLink(${ableton_link_SOURCE_DIR})

# ------------------------------------------------------------------------------
# MFDM - Drum Machine Plugin Target (VST3 + AU + Standalone from one codebase)
# ------------------------------------------------------------------------------
juce_add_plugin(MFDM
    PRODUCT_NAME "MFDM - Drum Machine"
    COMPANY_NAME "MFDM Audio"
    COMPANY_WEBSITE "https://github.com/mauro-titanio/mfdm-drum-machine"
    BUNDLE_ID "com.mfdm.drummachine"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Mfdm
    PLUGIN_CODE MFDM
    FORMATS AU VST3 Standalone
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Drum
    MICROPHONE_PERMISSION_ENABLED FALSE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon_1024.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon_256.png"
)

juce_generate_juce_header(MFDM)

set(MFDM_DSP_SOURCES
    src/dsp/BassDrum1Voice.cpp
    src/dsp/BassDrum2Voice.cpp
    src/dsp/MachineVoice.cpp
    src/dsp/SnareVoice.cpp
    src/dsp/ClapVoice.cpp
    src/dsp/RimshotVoice.cpp
    src/dsp/HiHatsVoice.cpp
    src/dsp/CymbalSampleBank.cpp
    src/dsp/CymbalsVoice.cpp
    src/dsp/MasterSection.cpp
)

set(MFDM_SEQ_SOURCES
    src/sequencer/GridSequencerEngine.cpp
    src/presets/PresetManager.cpp
)

set(MFDM_SYNC_SOURCES
    src/sync/LinkBridge.cpp
    src/sync/MidiClockHandler.cpp
    src/sync/ClockEngine.cpp
)

set(MFDM_UI_SOURCES
    src/ui/VoltLookAndFeel.cpp
    src/ui/CustomControls.cpp
    src/ui/VoicePanels.cpp
    src/ui/TopBarComponent.cpp
    src/ui/DrumGridPanel.cpp
)

set(MFDM_CORE_SOURCES
    src/Parameters.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    ${MFDM_DSP_SOURCES}
    ${MFDM_SEQ_SOURCES}
    ${MFDM_SYNC_SOURCES}
    ${MFDM_UI_SOURCES}
)

target_sources(MFDM PRIVATE ${MFDM_CORE_SOURCES})

target_include_directories(MFDM PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(MFDM PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_MODAL_LOOPS_PERMITTED=0
    VOLT10_HAS_ABLETON_LINK=1
)

target_compile_options(MFDM PRIVATE
    $<$<CXX_COMPILER_ID:AppleClang,Clang>:-Wall -Wextra -Wno-unused-parameter -Wno-switch-enum>
)

target_link_libraries(MFDM
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
        Ableton::Link
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if(APPLE AND TARGET MFDM_Standalone)
    target_compile_definitions(MFDM_Standalone PRIVATE MFDM_IS_STANDALONE_TARGET=1)
endif()

# ------------------------------------------------------------------------------
# Unit & Integration Tests (CTest)
# ------------------------------------------------------------------------------
enable_testing()

add_executable(MfdmTests
    tests/TestMain.cpp
    tests/DspTests.cpp
    tests/SequencerTests.cpp
    tests/SyncTests.cpp
    tests/ProcessorTests.cpp
    src/Parameters.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    ${MFDM_DSP_SOURCES}
    ${MFDM_SEQ_SOURCES}
    ${MFDM_SYNC_SOURCES}
    ${MFDM_UI_SOURCES}
)

target_include_directories(MfdmTests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(MfdmTests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    VOLT10_HAS_ABLETON_LINK=1
)

target_link_libraries(MfdmTests PRIVATE
    juce::juce_core
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    Ableton::Link
)

add_test(NAME DspUtils COMMAND MfdmTests DspUtils)
add_test(NAME BD1 COMMAND MfdmTests BD1)
add_test(NAME BD2 COMMAND MfdmTests BD2)
add_test(NAME Machine COMMAND MfdmTests Machine)
add_test(NAME Snare COMMAND MfdmTests Snare)
add_test(NAME Clap COMMAND MfdmTests Clap)
add_test(NAME Rimshot COMMAND MfdmTests Rimshot)
add_test(NAME HiHats COMMAND MfdmTests HiHats)
add_test(NAME Cymbals COMMAND MfdmTests Cymbals)
add_test(NAME Master COMMAND MfdmTests Master)
add_test(NAME Sequencer COMMAND MfdmTests Sequencer)
add_test(NAME Presets COMMAND MfdmTests Presets)
add_test(NAME Sync COMMAND MfdmTests Sync)
add_test(NAME ProcessorIntegration COMMAND MfdmTests ProcessorIntegration)
add_test(NAME MfdmAllTests COMMAND MfdmTests)
