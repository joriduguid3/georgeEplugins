# ---------------------------------------------------------------------------
# Smooth — dynamic resonance suppressor
# ---------------------------------------------------------------------------
project(Smooth VERSION 0.1.0)

juce_add_plugin(Smooth
    PRODUCT_NAME            "Smooth"
    COMPANY_NAME            "Music Plugins"
    BUNDLE_ID               "com.musicplugins.smooth"

    # Same manufacturer code as ShaperFaux (so both appear under
    # "Music Plugins" in Logic), plus Smooth's own unique plugin code.
    # Never change either code after you start using the plugin in projects,
    # or Logic will treat it as a new plugin.
    PLUGIN_MANUFACTURER_CODE Mplg
    PLUGIN_CODE             Smth

    # AU is what Logic Pro loads. VST3 covers most other DAWs. Standalone is
    # a small app that is handy for quick testing without a DAW.
    FORMATS                 AU VST3 Standalone

    # A plain audio effect (AU type 'aufx'). Unlike ShaperFaux it never needs
    # MIDI. The external sidechain is an extra audio input bus, which Logic
    # shows as the "Side Chain" menu in the plugin header.
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    # The graph uses the Delete key to remove bands.
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE

    AU_MAIN_TYPE            kAudioUnitType_Effect
    VST3_CATEGORIES         Fx EQ Dynamics

    # After building, copy the plugin into ~/Library/Audio/Plug-Ins/... so
    # Logic can find it straight away.
    COPY_PLUGIN_AFTER_BUILD TRUE
)

# Every .cpp/.h under Source/ is part of the plugin. CONFIGURE_DEPENDS makes
# CMake notice new files automatically on the next build.
file(GLOB_RECURSE smooth_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h")
target_sources(Smooth PRIVATE ${smooth_sources})
target_include_directories(Smooth PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")

target_compile_definitions(Smooth PUBLIC
    JUCE_WEB_BROWSER=0      # we don't embed a web view
    JUCE_USE_CURL=0         # we don't make network requests
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Smooth
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Unit tests: a small console app that exercises the DSP code without needing
# a DAW. Run with:  ctest --test-dir build -C Release
# ---------------------------------------------------------------------------
if(MUSIC_PLUGINS_BUILD_TESTS)
    juce_add_console_app(SmoothTests PRODUCT_NAME "SmoothTests")

    file(GLOB smooth_test_sources CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/Tests/*.cpp")
    target_sources(SmoothTests PRIVATE ${smooth_test_sources})
    target_include_directories(SmoothTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")

    target_compile_definitions(SmoothTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)

    target_link_libraries(SmoothTests
        PRIVATE
            juce::juce_audio_processors
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    add_test(NAME SmoothTests COMMAND SmoothTests)
endif()
