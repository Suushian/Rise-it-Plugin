cmake_minimum_required(VERSION 3.24)

# JUCE 9 requires C in LANGUAGES in addition to CXX.
project(RiseIt VERSION 0.1.0 LANGUAGES C CXX)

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
option(RISEIT_FETCH_SIGNALSMITH "Fetch Signalsmith Stretch + Linear and verify header integration" ON)
option(RISEIT_COPY_PLUGIN_AFTER_BUILD "Copy built VST3 to system folder after build" OFF)

include(cmake/Dependencies.cmake)

# ==============================================================================
# riseit_common — Pure C++20 core utilities (zero JUCE dependency)
# ==============================================================================
add_library(riseit_common STATIC
    src/common/RiseItConfig.h
    src/common/DeterministicRng.h
    src/common/Timing.h
    src/common/ExportNaming.h
    src/common/ExportNaming.cpp
    src/common/SpikeWavGenerator.h
    src/common/SpikeWavGenerator.cpp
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
# RiseIt — JUCE VST3 Plugin (Phase 0 bootstrap + drag-in / drag-out spike)
# ==============================================================================
if(RISEIT_BUILD_PLUGIN)
    set(RISEIT_FORMATS VST3)
    if(RISEIT_BUILD_STANDALONE)
        list(APPEND RISEIT_FORMATS Standalone)
    endif()

    juce_add_plugin(RiseIt
        VERSION ${PROJECT_VERSION}
        COMPANY_NAME "RiseIt"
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
    )

    target_compile_definitions(RiseIt
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
            RISEIT_VERSION_STRING="${PROJECT_VERSION}"
    )

    target_link_libraries(RiseIt
        PRIVATE
            riseit_common
            juce::juce_audio_utils
            juce::juce_audio_formats
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags
    )

    if(RISEIT_FETCH_SIGNALSMITH)
        target_link_libraries(RiseIt PRIVATE signalsmith-stretch)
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
        target_link_libraries(riseit_tests PRIVATE signalsmith-stretch)
        target_compile_definitions(riseit_tests PRIVATE RISEIT_HAS_SIGNALSMITH=1)
    endif()

    if(MSVC)
        target_compile_options(riseit_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(riseit_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME riseit_unit_tests COMMAND riseit_tests)
endif()
