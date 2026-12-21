cmake_minimum_required(VERSION 3.22)

project(VelvetStringStudio VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(VelvetStringStudio
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "Velvet String"
    BUNDLE_ID "com.velvetstring.studio"
    PLUGIN_MANUFACTURER_CODE Vstr
    PLUGIN_CODE VtSs
    PRODUCT_NAME "Velvet String Studio"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS VST3 Standalone
)

juce_generate_juce_header(VelvetStringStudio)

target_sources(VelvetStringStudio PRIVATE
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/PluckedStringVoice.h
    Source/InstrumentParameters.h
    Source/SampleLibrary.h
    Source/SampleBankMapping.h
    Source/SampleBankService.h
    Source/SampledGuitarVoice.h
    Source/StudioEffects.h
    Source/RhythmEngine.h
)

target_compile_definitions(VelvetStringStudio PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

target_link_libraries(VelvetStringStudio PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

juce_add_console_app(BankCheck PRODUCT_NAME "BankCheck")
juce_generate_juce_header(BankCheck)
target_sources(BankCheck PRIVATE Tests/BankCheck.cpp)
target_include_directories(BankCheck PRIVATE Source)
target_link_libraries(BankCheck PRIVATE
    juce::juce_audio_formats
    juce::juce_audio_basics
    juce::juce_recommended_config_flags
)
