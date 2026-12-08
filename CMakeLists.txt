cmake_minimum_required(VERSION 3.24)

# JUCE 9 requires C in LANGUAGES in addition to CXX.
project(RiseIt VERSION 1.1.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Keep MSVC source encoding strictly UTF-8, avoid legacy min/max macros,
# and statically link the MSVC runtime (/MT) so RiseIt.vst3 does not depend
# on a newer msvcp140.dll installed on the user's machine.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options(/utf-8)
    add_compile_definitions(NOMINMAX _USE_MATH_DEFINES)
endif()

option(RISEIT_BUILD_PLUGIN "Build RiseIt VST3 plugin target (requires JUCE)" ON)
option(RISEIT_BUILD_STANDALONE "Also build Standalone app alongside VST3" OFF)
option(RISEIT_BUILD_TESTS "Build doctest unit test suite" ON)
option(RISEIT_BUILD_BENCH "Build offline DSP benchmark CLI tool" OFF)
option(RISEIT_FETCH_SIGNALSMITH "Fetch Signalsmith Stretch + Linear and verify header integration" ON)
option(RISEIT_COPY_PLUGIN_AFTER_BUILD "Copy built VST3 to system folder after build" OFF)

include(cmake/Dependencies.cmake)

# ==============================================================================
# riseit_common — Pure C++20 core utilities (zero JUCE dependency)
# ==============================================================================
add_library(riseit_common STATIC
    src/common/RiseItConfig.h
    src/common/PaletteTokens.h
    src/common/DeterministicRng.h
    src/common/Timing.h
    src/common/ExportNaming.h
    src/common/ExportNaming.cpp
    src/common/SpikeWavGenerator.h
    src/common/SpikeWavGenerator.cpp
    src/common/StateContainer.h
    src/common/StateContainer.cpp
    src/common/SettingsManager.h
    src/common/SettingsManager.cpp
)

target_include_directories(riseit_common
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(riseit_common PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(riseit_common PRIVATE /W4 /permissive-)
else()
    target_compile_options(riseit_common PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ==============================================================================
# riseit_dsp — Pure C++20 offline DSP engine & WAV export (zero JUCE dependency)
# ==============================================================================
if(RISEIT_FETCH_SIGNALSMITH)
    add_library(riseit_dsp STATIC
        src/dsp/AudioBuffer.h
        src/dsp/Curves.h
        src/dsp/DspParams.h
        src/dsp/Fixtures.h
        src/dsp/SourceManager.h
        src/dsp/SourceManager.cpp
        src/dsp/LoopExtender.h
        src/dsp/LoopExtender.cpp
        src/dsp/ReverseReverbBase.h
        src/dsp/ReverseReverbBase.cpp
        src/dsp/StretchPitch.h
        src/dsp/StretchPitch.cpp
        src/dsp/StutterLane.h
        src/dsp/StutterLane.cpp
        src/dsp/FilterLane.h
        src/dsp/FilterLane.cpp
        src/dsp/NoiseLane.h
        src/dsp/NoiseLane.cpp
        src/dsp/AmpLane.h
        src/dsp/AmpLane.cpp
        src/dsp/SpaceLane.h
        src/dsp/SpaceLane.cpp
        src/dsp/WidthLane.h
        src/dsp/WidthLane.cpp
        src/dsp/PresetLibrary.h
        src/dsp/PresetLibrary.cpp
        src/dsp/Safety.h
        src/dsp/Safety.cpp
        src/dsp/PreviewPlayer.h
        src/dsp/PreviewPlayer.cpp
        src/dsp/RenderEngine.h
        src/dsp/RenderEngine.cpp
    )

    target_link_libraries(riseit_dsp
        PUBLIC
            riseit_common
            signalsmith-stretch
    )

    target_compile_features(riseit_dsp PUBLIC cxx_std_20)

    if(MSVC)
        target_compile_options(riseit_dsp PRIVATE /W4 /permissive-)
    else()
        target_compile_options(riseit_dsp PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

# ==============================================================================
# RiseIt — JUCE VST3 Plugin (Phase 0 bootstrap + drag-in / drag-out spike)
# ==============================================================================
if(RISEIT_BUILD_PLUGIN)
    set(RISEIT_FORMATS VST3)
    if(RISEIT_BUILD_STANDALONE)
        list(APPEND RISEIT_FORMATS Standalone)
    endif()

    juce_add_plugin(RiseIt
        VERSION ${PROJECT_VERSION}
        COMPANY_NAME "SUSHIAN"
        PRODUCT_NAME "RiseIt"
        PLUGIN_MANUFACTURER_CODE Rsit
        PLUGIN_CODE Rst0
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD ${RISEIT_COPY_PLUGIN_AFTER_BUILD}
        VST3_CATEGORIES Fx Tools
        FORMATS ${RISEIT_FORMATS}
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
    )

    target_sources(RiseIt
        PRIVATE
            src/plugin/PluginProcessor.h
            src/plugin/PluginProcessor.cpp
            src/plugin/PluginEditor.h
            src/plugin/PluginEditor.cpp
            src/ui/Theme.h
            src/ui/HardwareWidgets.h
            src/ui/HardwareWidgets.cpp
            src/ui/PresetBrowserOverlay.h
            src/ui/PresetBrowserOverlay.cpp
            src/ui/WaveformView.h
            src/ui/WaveformView.cpp
            src/ui/ExternalDragButton.h
            src/ui/ExternalDragButton.cpp
            src/ui/SettingsOverlay.h
            src/ui/SettingsOverlay.cpp
    )

    target_compile_definitions(RiseIt
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
            RISEIT_VERSION_STRING="${PROJECT_VERSION}"
    )

    juce_add_binary_data(RiseItAssets
        NAMESPACE RiseItAssets
        HEADER_NAME RiseItAssets.h
        SOURCES
            assets/fonts/OrbitronSemiBold.ttf
            assets/fonts/OrbitronBold.ttf
            assets/fonts/OrbitronExtraBold.ttf
            assets/fonts/OxaniumRegular.ttf
            assets/fonts/OxaniumMedium.ttf
            assets/fonts/OxaniumSemiBold.ttf
            assets/fonts/OxaniumBold.ttf
            assets/fonts/JetBrainsMonoMedium.ttf
    )

    target_link_libraries(RiseIt
        PRIVATE
            RiseItAssets
            riseit_common
            juce::juce_audio_utils
            juce::juce_audio_formats
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags
    )

    if(RISEIT_FETCH_SIGNALSMITH)
        target_link_libraries(RiseIt PRIVATE riseit_dsp)
    endif()
endif()

# ==============================================================================
# riseit_tests — Pure C++20 unit tests (doctest)
# ==============================================================================
if(RISEIT_BUILD_TESTS)
    include(CTest)
    enable_testing()

    add_executable(riseit_tests
        tests/test_common.cpp
    )

    target_link_libraries(riseit_tests
        PRIVATE
            riseit_common
            doctest::doctest
    )

    if(RISEIT_FETCH_SIGNALSMITH)
        target_sources(riseit_tests PRIVATE tests/test_dsp.cpp tests/test_phase2.cpp tests/test_phase3.cpp tests/test_phase4.cpp tests/test_phase5.cpp)
        target_link_libraries(riseit_tests PRIVATE riseit_dsp)
        target_compile_definitions(riseit_tests PRIVATE RISEIT_HAS_SIGNALSMITH=1)
    endif()

    if(MSVC)
        target_compile_options(riseit_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(riseit_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME riseit_unit_tests COMMAND riseit_tests)
endif()

# ==============================================================================
# riseit_bench — Optional offline DSP benchmark CLI
# ==============================================================================
if(RISEIT_BUILD_BENCH AND RISEIT_FETCH_SIGNALSMITH)
    add_executable(riseit_bench
        tools/riseit_bench.cpp
    )

    target_link_libraries(riseit_bench
        PRIVATE
            riseit_dsp
    )

    if(WIN32)
        target_link_libraries(riseit_bench PRIVATE psapi)
    endif()

    if(MSVC)
        target_compile_options(riseit_bench PRIVATE /W4 /permissive-)
    else()
        target_compile_options(riseit_bench PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()
