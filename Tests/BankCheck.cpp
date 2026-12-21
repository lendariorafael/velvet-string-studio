#include "SampleBankMapping.h"
#include "SampledGuitarVoice.h"
#include "StudioEffects.h"
#include "RhythmEngine.h"
#include <cmath>
#include <iostream>
#include <vector>

int main (int argc, char** argv)
{
    if (argc != 2)
    {
        std::cerr << "Pass the bank directory.\n";
        return 1;
    }

    const juce::File root (juce::String::fromUTF8 (argv[1]));
    for (const auto* name : { "primary.sfz", "secondary.sfz", "nylon.sfz", "steel.sfz" })
    {
        std::vector<SampleLibrary::Zone> zones;
        juce::String error;
        if (! SampleBankMapping::readRegionMap (root.getChildFile ("Maps").getChildFile (name), root, zones, error))
        {
            std::cerr << error.toStdString() << "\n";
            return 2;
        }

        SampleLibrary library;
        constexpr std::size_t limit = std::size_t { 2 } * 1024 * 1024 * 1024;
        if (! library.load (zones, limit, error))
        {
            std::cerr << error.toStdString() << "\n";
            return 3;
        }

        if (juce::String (name) == "nylon.sfz" || juce::String (name) == "steel.sfz")
        {
            const int top = juce::String (name) == "nylon.sfz" ? 83 : 84;
            for (int note = 40; note <= top; ++note)
                for (const int velocity : { 1, 42, 48, 49, 85, 86, 96, 97, 127 })
                    if (library.select (note, velocity, 0) == nullptr) return 9;
        }

        const auto* sample = library.select (60, 100, 0);
        SampledGuitarVoice voice;
        voice.prepare (48000.0);
        voice.setExpression (0.0f, 0.15f, 5.0f);
        if (sample == nullptr || ! voice.noteOn (sample, 60, 0.8f, 0.0f))
            return 4;

        double energy = 0.0;
        for (int i = 0; i < 4096; ++i)
        {
            float left = 0.0f, right = 0.0f;
            voice.renderFrame (left, right);
            if (! std::isfinite (left) || ! std::isfinite (right)) return 5;
            energy += static_cast<double> (left) * left + static_cast<double> (right) * right;
        }
        voice.noteOff();
        if (energy <= 0.000001) return 6;
        std::cout << name << ": " << zones.size() << " zones, "
                  << library.getDecodedBytes() << " decoded bytes, energy " << energy << "\n";
    }

    StudioEffects effects;
    effects.prepare (48000.0, 256);
    juce::AudioBuffer<float> buffer (2, 1024);
    buffer.clear();
    buffer.setSample (0, 0, 0.5f);
    buffer.setSample (1, 0, 0.5f);
    effects.process (buffer, 120.0, 0.65f, 0.22f, 0.18f, 0.28f, 0.75f);
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            if (! std::isfinite (buffer.getSample (channel, i))) return 7;
    RhythmEngine rhythm;
    rhythm.prepare (48000.0);
    rhythm.setTempo (120.0, 1);
    rhythm.hold (60, 1, 0.8f);
    rhythm.hold (64, 1, 0.8f);
    int starts = 0, stops = 0, frames = 0;
    rhythm.render (0, 48000, 2,
        [&frames] (int, int count) { frames += count; },
        [&starts] (int, int, float) { ++starts; },
        [&stops] (int, int) { ++stops; });
    if (frames != 48000 || starts == 0 || stops == 0) return 8;
    return 0;
}
