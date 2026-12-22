# The SWITCHYARD plugin wrapper: what Logic sees (an AU MIDI effect, type aumi), the controls and the panel.
# The step logic and note handling live in ../engine.
#
# The identifiers below were chosen once, for the first build, and must never change
# (Logic finds saved projects' plugins by them).

juce_add_plugin(Switchyard
    COMPANY_NAME                "particledots"
    BUNDLE_ID                   com.particledots.switchyard
    PLUGIN_MANUFACTURER_CODE    Pdot
    PLUGIN_CODE                 Swyd
    FORMATS                     AU VST3
    PRODUCT_NAME                "Switchyard"
    PLUGIN_NAME                 "Switchyard"
    DESCRIPTION                 "16-step two-clock grid sequencer MIDI effect (not a Nonlinear Circuits product)"
    IS_SYNTH                    FALSE
    IS_MIDI_EFFECT              TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx
    AU_MAIN_TYPE                kAudioUnitType_MIDIProcessor
)

target_sources(Switchyard PRIVATE
    Source/Parameters.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Controls.cpp
)

target_compile_definitions(Switchyard PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Switchyard
    PRIVATE
        switchyard_engine
        SwitchyardFonts
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
