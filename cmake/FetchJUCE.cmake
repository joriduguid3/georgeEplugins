# ---------------------------------------------------------------------------
# Downloads JUCE (the C++ audio-plugin framework) at configure time.
#
# We pin an exact release tag so every machine builds against the same JUCE.
# To upgrade JUCE later, change JUCE_GIT_TAG and re-run CMake.
#
# Tip: if you already have JUCE checked out somewhere, you can skip the
# download with:  cmake -B build -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
# ---------------------------------------------------------------------------
include(FetchContent)

set(JUCE_GIT_TAG "8.0.9" CACHE STRING "JUCE release tag to build against")

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        ${JUCE_GIT_TAG}
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)

FetchContent_MakeAvailable(JUCE)
