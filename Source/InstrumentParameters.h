#pragma once

#include <JuceHeader.h>
#include <memory>

namespace InstrumentParameters
{
    inline constexpr const char* brightness = "brightness";
    inline constexpr const char* damping = "damping";
    inline constexpr const char* outputLevel = "outputLevel";

    inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { brightness, 1 }, "Brilho",
            juce::NormalisableRange<float> { 0.0f, 1.0f, 0.001f }, 0.65f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { damping, 1 }, "Amortecimento",
            juce::NormalisableRange<float> { 0.0f, 1.0f, 0.001f }, 0.35f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { outputLevel, 1 }, "Volume de saida",
            juce::NormalisableRange<float> { -24.0f, 6.0f, 0.1f }, 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));

        return layout;
    }
}
