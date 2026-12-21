#pragma once

#include <JuceHeader.h>
#include <memory>

namespace InstrumentParameters
{
    inline constexpr const char* brightness = "brightness";
    inline constexpr const char* damping = "damping";
    inline constexpr const char* outputLevel = "outputLevel";
    inline constexpr const char* instrument = "instrument";
    inline constexpr const char* chorus = "chorus";
    inline constexpr const char* delay = "delay";
    inline constexpr const char* reverb = "reverb";
    inline constexpr const char* effectMix = "effectMix";
    inline constexpr const char* palmMute = "palmMute";
    inline constexpr const char* vibrato = "vibrato";
    inline constexpr const char* vibratoRate = "vibratoRate";
    inline constexpr const char* humanize = "humanize";
    inline constexpr const char* slide = "slide";
    inline constexpr const char* legato = "legato";
    inline constexpr const char* fretNoise = "fretNoise";
    inline constexpr const char* rhythmMode = "rhythmMode";
    inline constexpr const char* rhythmDivision = "rhythmDivision";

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

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { instrument, 1 }, "Instrumento",
            juce::StringArray { "Eletrica A", "Eletrica B", "Nylon", "Aco" }, 0));

        auto addAmount = [&layout] (const char* id, const char* name, float initial)
        {
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { id, 1 }, name,
                juce::NormalisableRange<float> { 0.0f, 1.0f, 0.001f }, initial));
        };
        addAmount (chorus, "Chorus", 0.22f);
        addAmount (delay, "Delay", 0.18f);
        addAmount (reverb, "Reverb", 0.28f);
        addAmount (effectMix, "Mix de efeitos", 0.75f);
        addAmount (palmMute, "Palm mute", 0.0f);
        addAmount (vibrato, "Vibrato", 0.0f);
        addAmount (vibratoRate, "Taxa de vibrato", 0.35f);
        addAmount (humanize, "Humanizar", 0.15f);
        addAmount (slide, "Slide", 0.0f);
        addAmount (legato, "Legato", 0.0f);
        addAmount (fretNoise, "Ruido de corda", 0.10f);
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { rhythmMode, 1 }, "Ritmo",
            juce::StringArray { "Manual", "Arpejo", "Batida A", "Batida B" }, 0));
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { rhythmDivision, 1 }, "Divisao",
            juce::StringArray { "Seminima", "Colcheia", "Pontuada", "Semicolcheia" }, 1));

        return layout;
    }
}
