juce_add_plugin(Zockwerk
    PRODUCT_NAME "Zockwerk"
    COMPANY_NAME "Zockwerk"
    BUNDLE_ID org.zockwerk.plugin
    PLUGIN_MANUFACTURER_CODE Zock
    PLUGIN_CODE Zkw1
    FORMATS Standalone VST3
    VST3_CATEGORIES Instrument
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(ZockwerkPresets HEADER_NAME PresetData.h NAMESPACE PresetData SOURCES
    "${PROJECT_SOURCE_DIR}/presets/snake-bass.json"
    "${PROJECT_SOURCE_DIR}/presets/pong-bass.json")

target_sources(Zockwerk PRIVATE Editor.cpp Processor.cpp Simulation.cpp)
target_compile_definitions(Zockwerk PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Zockwerk
    PRIVATE zockwerk_modules zockwerk_input ZockwerkPresets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
