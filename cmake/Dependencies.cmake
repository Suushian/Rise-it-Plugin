# Pinned third-party dependencies for reproducible builds (NFR-11, AD-06, AD-09, AD-18).
# All archives reference immutable Git commit SHAs rather than moving branches.

include(FetchContent)

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

# ------------------------------------------------------------------------------
# JUCE 9.0.6 — Plugin framework, UI, audio formats, OS drag-and-drop
# License: Private / personal non-distributed use (AD-09); repo must be Private.
# Tag: 9.0.6 | Commit: 654bdbc7a9db0dae90849b44abe91f339e9f0768
# ------------------------------------------------------------------------------
set(RISEIT_JUCE_VERSION "9.0.6")
set(RISEIT_JUCE_COMMIT  "654bdbc7a9db0dae90849b44abe91f339e9f0768")

if(RISEIT_BUILD_PLUGIN)
    FetchContent_Declare(
        juce
        URL "https://github.com/juce-framework/JUCE/archive/${RISEIT_JUCE_COMMIT}.tar.gz"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(juce)
endif()

# ------------------------------------------------------------------------------
# Signalsmith Linear 0.6.4 + Signalsmith Stretch 1.4.0 — Spectral pitch/time (MIT)
# linear  Tag: 0.6.4 | Commit: de55e6a50ffcf6f8f43f649692d94691c7025151
# stretch Tag: 1.4.0 | Commit: a670068d9aeb64913331d5cc29337b19a457a7df
# ------------------------------------------------------------------------------
set(RISEIT_SIGNALSMITH_LINEAR_VERSION  "0.6.4")
set(RISEIT_SIGNALSMITH_LINEAR_COMMIT   "de55e6a50ffcf6f8f43f649692d94691c7025151")
set(RISEIT_SIGNALSMITH_STRETCH_VERSION "1.4.0")
set(RISEIT_SIGNALSMITH_STRETCH_COMMIT  "a670068d9aeb64913331d5cc29337b19a457a7df")

if(RISEIT_FETCH_SIGNALSMITH)
    FetchContent_Declare(
        signalsmith-linear
        URL "https://github.com/Signalsmith-Audio/linear/archive/${RISEIT_SIGNALSMITH_LINEAR_COMMIT}.tar.gz"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(signalsmith-linear)

    FetchContent_Declare(
        signalsmith-stretch
        URL "https://github.com/Signalsmith-Audio/signalsmith-stretch/archive/${RISEIT_SIGNALSMITH_STRETCH_COMMIT}.tar.gz"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(signalsmith-stretch)
endif()

# ------------------------------------------------------------------------------
# doctest v2.5.3 — Fast single-header C++ unit testing framework (MIT, AD-18)
# Tag: v2.5.3 | Commit: 2d0a9359a60c51affe2a9bebb1be1dca47868151
# ------------------------------------------------------------------------------
set(RISEIT_DOCTEST_VERSION "v2.5.3")
set(RISEIT_DOCTEST_COMMIT  "2d0a9359a60c51affe2a9bebb1be1dca47868151")

if(RISEIT_BUILD_TESTS)
    set(DOCTEST_WITH_TESTS OFF CACHE BOOL "" FORCE)
    set(DOCTEST_WITH_MAIN_IN_STATIC_LIB OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        doctest
        URL "https://github.com/doctest/doctest/archive/${RISEIT_DOCTEST_COMMIT}.tar.gz"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(doctest)
endif()
