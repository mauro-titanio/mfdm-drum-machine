cmake_minimum_required(VERSION 3.22)

project(VOLT-10 VERSION 1.0.0 LANGUAGES C CXX)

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
# VOLT-10 Core Plugin Target (VST3 + AU + Standalone from one codebase)
# ------------------------------------------------------------------------------
juce_add_plugin(VOLT10
    PRODUCT_NAME "VOLT-10"
    COMPANY_NAME "VOLT Audio"
    COMPANY_WEBSITE "https://voltaudio.local"
    BUNDLE_ID "com.voltaudio.volt10"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Volt
    PLUGIN_CODE Vl10
    FORMATS AU VST3 Standalone
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Drum
    MICROPHONE_PERMISSION_ENABLED FALSE
)

juce_generate_juce_header(VOLT10)

set(VOLT10_DSP_SOURCES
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

set(VOLT10_SEQ_SOURCES
    src/sequencer/SequencerEngine.cpp
    src/sequencer/PatternStorage.cpp
)

set(VOLT10_SYNC_SOURCES
    src/sync/LinkBridge.cpp
    src/sync/MidiClockHandler.cpp
    src/sync/ClockEngine.cpp
)

set(VOLT10_UI_SOURCES
    src/ui/VoltLookAndFeel.cpp
    src/ui/CustomControls.cpp
    src/ui/VoicePanels.cpp
    src/ui/ControlBarPanel.cpp
    src/ui/StepRowPanel.cpp
)

set(VOLT10_CORE_SOURCES
    src/Parameters.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    ${VOLT10_DSP_SOURCES}
    ${VOLT10_SEQ_SOURCES}
    ${VOLT10_SYNC_SOURCES}
    ${VOLT10_UI_SOURCES}
)

target_sources(VOLT10 PRIVATE ${VOLT10_CORE_SOURCES})

target_include_directories(VOLT10 PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(VOLT10 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_MODAL_LOOPS_PERMITTED=0
    VOLT10_HAS_ABLETON_LINK=1
)

target_compile_options(VOLT10 PRIVATE
    $<$<CXX_COMPILER_ID:AppleClang,Clang>:-Wall -Wextra -Wno-unused-parameter -Wno-switch-enum>
)

target_link_libraries(VOLT10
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

# Ensure Standalone target knows it is Standalone at runtime via JUCE wrapperType
# and links CoreAudio/CoreMIDI/Foundation cleanly on macOS.
if(APPLE AND TARGET VOLT10_Standalone)
    target_compile_definitions(VOLT10_Standalone PRIVATE VOLT10_IS_STANDALONE_TARGET=1)
endif()

# ------------------------------------------------------------------------------
# Unit & Integration Tests (CTest)
# ------------------------------------------------------------------------------
enable_testing()

add_executable(Volt10Tests
    tests/TestMain.cpp
    tests/DspTests.cpp
    tests/SequencerTests.cpp
    tests/SyncTests.cpp
    tests/ProcessorTests.cpp
    src/Parameters.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    ${VOLT10_DSP_SOURCES}
    ${VOLT10_SEQ_SOURCES}
    ${VOLT10_SYNC_SOURCES}
    ${VOLT10_UI_SOURCES}
)

target_include_directories(Volt10Tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(Volt10Tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    VOLT10_HAS_ABLETON_LINK=1
)

target_link_libraries(Volt10Tests PRIVATE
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

add_test(NAME DspUtils COMMAND Volt10Tests DspUtils)
add_test(NAME BD1 COMMAND Volt10Tests BD1)
add_test(NAME BD2 COMMAND Volt10Tests BD2)
add_test(NAME Machine COMMAND Volt10Tests Machine)
add_test(NAME Snare COMMAND Volt10Tests Snare)
add_test(NAME Clap COMMAND Volt10Tests Clap)
add_test(NAME Rimshot COMMAND Volt10Tests Rimshot)
add_test(NAME HiHats COMMAND Volt10Tests HiHats)
add_test(NAME Cymbals COMMAND Volt10Tests Cymbals)
add_test(NAME Master COMMAND Volt10Tests Master)
add_test(NAME Sequencer COMMAND Volt10Tests Sequencer)
add_test(NAME Storage COMMAND Volt10Tests Storage)
add_test(NAME Sync COMMAND Volt10Tests Sync)
add_test(NAME ProcessorIntegration COMMAND Volt10Tests ProcessorIntegration)
add_test(NAME Volt10AllTests COMMAND Volt10Tests)
