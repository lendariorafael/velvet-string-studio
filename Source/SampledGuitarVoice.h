#pragma once

#include "SampleLibrary.h"
#include <algorithm>
#include <cmath>
#include <cstddef>

// Plays one immutable sample from a loaded library.
// The library must remain alive and unchanged while this voice is active.
class SampledGuitarVoice final
{
public:
    void prepare (double newSampleRate) noexcept
    {
        reset();
        sampleRate = std::isfinite (newSampleRate) && newSampleRate > 0.0 ? newSampleRate : 0.0;
        updateReleaseMultiplier();
    }

    void reset() noexcept
    {
        leftData = nullptr;
        rightData = nullptr;
        frameCount = 0;
        position = 0.0;
        gain = 0.0f;
        attackGain = 0.0f;
        releasing = false;
    }

    void setReleaseSeconds (float seconds) noexcept
    {
        if (! std::isfinite (seconds))
            return;

        releaseSeconds = std::clamp (seconds, 0.005f, 2.0f);
        updateReleaseMultiplier();
    }

    bool noteOn (const SampleLibrary::Sample* sample, int midiNote, float velocity) noexcept
    {
        reset();
        if (sample == nullptr || sampleRate <= 0.0 || midiNote < 0 || midiNote > 127
            || ! std::isfinite (velocity) || velocity <= 0.0f
            || ! std::isfinite (sample->sampleRate) || sample->sampleRate <= 0.0)
            return false;

        const int channels = sample->audio.getNumChannels();
        const int frames = sample->audio.getNumSamples();
        if (channels < 1 || channels > 2 || frames < 1
            || sample->zone.rootNote < 0 || sample->zone.rootNote > 127)
            return false;

        const double pitchRatio = std::exp2 ((midiNote - sample->zone.rootNote) / 12.0);
        const double step = pitchRatio * sample->sampleRate / sampleRate;
        if (! std::isfinite (step) || step <= 0.0)
            return false;

        leftData = sample->audio.getReadPointer (0);
        rightData = sample->audio.getReadPointer (channels == 2 ? 1 : 0);
        frameCount = static_cast<std::size_t> (frames);
        increment = step;
        gain = std::clamp (velocity, 0.0f, 1.0f);
        attackStep = static_cast<float> (1.0 / std::max (1.0, sampleRate * 0.0005));
        endFadeFrames = std::max (1.0, sampleRate * 0.004 * increment);
        return true;
    }

    void noteOff() noexcept
    {
        if (isActive())
            releasing = true;
    }

    bool isActive() const noexcept { return leftData != nullptr; }

    // Outputs a single stereo frame without allocating or modifying the bank.
    void renderFrame (float& left, float& right) noexcept
    {
        left = 0.0f;
        right = 0.0f;
        if (! isActive())
            return;

        if (position >= static_cast<double> (frameCount))
        {
            reset();
            return;
        }

        const auto index = static_cast<std::size_t> (position);
        const float fraction = static_cast<float> (position - static_cast<double> (index));
        const float endFade = static_cast<float> (std::clamp (
            (static_cast<double> (frameCount) - position) / endFadeFrames, 0.0, 1.0));

        attackGain = std::min (1.0f, attackGain + attackStep);
        const float amplitude = gain * attackGain * endFade;
        left = interpolate (leftData, frameCount, index, fraction) * amplitude;
        right = interpolate (rightData, frameCount, index, fraction) * amplitude;

        if (releasing)
            gain *= releaseMultiplier;

        position += increment;
        if (position >= static_cast<double> (frameCount) || gain < 0.00001f)
            reset();
    }

private:
    static float interpolate (const float* data, std::size_t count,
                              std::size_t index, float t) noexcept
    {
        const auto last = count - 1;
        const float p0 = data[index > 0 ? index - 1 : 0];
        const float p1 = data[index];
        const float p2 = data[std::min (index + 1, last)];
        const float p3 = data[std::min (index + 2, last)];

        // Cubic interpolation through the two central samples.
        const float a = 0.5f * (-p0 + 3.0f * p1 - 3.0f * p2 + p3);
        const float b = 0.5f * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3);
        const float c = 0.5f * (-p0 + p2);
        return ((a * t + b) * t + c) * t + p1;
    }

    void updateReleaseMultiplier() noexcept
    {
        releaseMultiplier = sampleRate > 0.0
            ? static_cast<float> (std::exp (-1.0 / (sampleRate * releaseSeconds)))
            : 0.0f;
    }

    const float* leftData = nullptr;
    const float* rightData = nullptr;
    std::size_t frameCount = 0;
    double sampleRate = 0.0;
    double position = 0.0;
    double increment = 1.0;
    double endFadeFrames = 1.0;
    float gain = 0.0f;
    float attackGain = 0.0f;
    float attackStep = 1.0f;
    float releaseSeconds = 0.08f;
    float releaseMultiplier = 0.0f;
    bool releasing = false;
};
