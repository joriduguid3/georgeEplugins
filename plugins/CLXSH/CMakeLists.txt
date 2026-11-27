# ---------------------------------------------------------------------------
# CLXSH — dynamic sidechain EQ / frequency conflict manager
# ---------------------------------------------------------------------------
project(CLXSH VERSION 0.1.0)

juce_add_plugin(CLXSH
    PRODUCT_NAME            "CLXSH"
    COMPANY_NAME            "Music Plugins"
    BUNDLE_ID               "com.musicplugins.clxsh"

    # Same manufacturer code as ShaperFaux and Smooth (so all three appear
    # under "Music Plugins" in Logic), plus CLXSH's own unique plugin code.
    # Never change PLUGIN_CODE after you start using the plugin in projects,
    # or Logic will treat it as a new plugin.
    MANUFACTURER_CODE       Mplg
    PLUGIN_CODE             Clxs

    # AU is what Logic Pro loads. VST3 covers most other DAWs. Standalone is
    # a small app that is handy for quick testing without a DAW.
    FORMATS                 AU VST3 Standalone

    # A plain audio effect (AU type 'aufx'). The external sidechain is an
    # extra audio input bus, which Logic shows as the "Side Chain" menu in
    # the plugin header. CLXSH does nothing useful without it.
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE

    AU_MAIN_TYPE            kAudioUnitType_Effect
    VST3_CATEGORIES         Fx EQ Dynamics

    # After building, copy the plugin into ~/Library/Audio/Plug-Ins/... so
    # Logic can find it straight away.
    COPY_PLUGIN_AFTER_BUILD TRUE
)

# Every .cpp/.h under Source/ is part of the plugin. CONFIGURE_DEPENDS makes
# CMake notice new files automatically on the next build.
file(GLOB_RECURSE clxsh_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h")
target_sources(CLXSH PRIVATE ${clxsh_sources})
target_include_directories(CLXSH PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")

target_compile_definitions(CLXSH PUBLIC
    JUCE_WEB_BROWSER=0      # we don't embed a web view
    JUCE_USE_CURL=0         # we don't make network requests
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(CLXSH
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
    juce_add_console_app(CLXSHTests PRODUCT_NAME "CLXSHTests")

    file(GLOB clxsh_test_sources CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/Tests/*.cpp")
    target_sources(CLXSHTests PRIVATE ${clxsh_test_sources})
    target_include_directories(CLXSHTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")

    target_compile_definitions(CLXSHTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)

    target_link_libraries(CLXSHTests
        PRIVATE
            juce::juce_audio_processors
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    add_test(NAME CLXSHTests COMMAND CLXSHTests)
endif()
