# ---------------------------------------------------------------------------
# ShaperFaux — multi-effect modulation plugin
# ---------------------------------------------------------------------------
project(ShaperFaux VERSION 0.1.0)

juce_add_plugin(ShaperFaux
    PRODUCT_NAME            "ShaperFaux"
    COMPANY_NAME            "Music Plugins"
    BUNDLE_ID               "com.musicplugins.shaperfaux"

    # Four-character IDs used by hosts to identify the plugin.
    # PLUGIN_MANUFACTURER_CODE must contain at least one upper-case letter
    # (Apple reserves all-lowercase codes). Never change either code after you
    # start using the plugin in projects, or Logic will treat it as a new plugin.
    PLUGIN_MANUFACTURER_CODE Mplg
    PLUGIN_CODE             Shfx

    # AU is what Logic Pro loads. VST3 covers most other DAWs. Standalone is
    # a small app that is handy for quick testing without a DAW.
    FORMATS                 AU VST3 Standalone

    # It is an audio effect that ALSO listens to MIDI (for MIDI-triggered
    # modulation). In AU terms this makes it a "MIDI-controlled effect"
    # (type 'aumf'), which Logic shows in the Audio FX slot with a MIDI
    # side-chain selector in the plugin header.
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        TRUE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE

    AU_MAIN_TYPE            kAudioUnitType_MusicEffect
    VST3_CATEGORIES         Fx Modulation

    # After building, copy the plugin into ~/Library/Audio/Plug-Ins/... so
    # Logic can find it straight away.
    COPY_PLUGIN_AFTER_BUILD TRUE
)

# Every .cpp/.h under Source/ is part of the plugin. CONFIGURE_DEPENDS makes
# CMake notice new files automatically on the next build.
file(GLOB_RECURSE shaperfaux_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h")
target_sources(ShaperFaux PRIVATE ${shaperfaux_sources})
target_include_directories(ShaperFaux PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")

target_compile_definitions(ShaperFaux PUBLIC
    JUCE_WEB_BROWSER=0      # we don't embed a web view
    JUCE_USE_CURL=0         # we don't make network requests
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(ShaperFaux
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Unit tests: a small console app that exercises the DSP/modulation code
# without needing a DAW. Run with:  ctest --test-dir build -C Release
# ---------------------------------------------------------------------------
if(MUSIC_PLUGINS_BUILD_TESTS)
    juce_add_console_app(ShaperFauxTests PRODUCT_NAME "ShaperFauxTests")

    file(GLOB shaperfaux_test_sources CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/Tests/*.cpp")
    target_sources(ShaperFauxTests PRIVATE ${shaperfaux_test_sources})
    target_include_directories(ShaperFauxTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")

    target_compile_definitions(ShaperFauxTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)

    target_link_libraries(ShaperFauxTests
        PRIVATE
            juce::juce_audio_processors
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    add_test(NAME ShaperFauxTests COMMAND ShaperFauxTests)
endif()
