#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// A monophonic, plucked-string waveguide voice.
// Call prepare outside the audio callback before starting notes.
class PluckedStringVoice final
{
public:
    void prepare (double newSampleRate)
    {
        active = false;
        if (! std::isfinite (newSampleRate) || newSampleRate <= 0.0)
        {
            sampleRate = 0.0;
            delayLine.clear();
            return;
        }

        sampleRate = newSampleRate;
        // The lowest supported pitch is MIDI note 0.
        const auto capacity = static_cast<std::size_t> (std::ceil (sampleRate / 8.0)) + 8;
        delayLine.assign (capacity, 0.0f);
        smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.02 * sampleRate)));
        releaseMultiplier = static_cast<float> (std::exp (-1.0 / (0.08 * sampleRate)));
        reset();
    }

    void reset() noexcept
    {
        active = false;
        releasing = false;
        writeIndex = 0;
        previousDelayed = 0.0f;
        releaseGain = 1.0f;
        estimatedLevel = 0.0f;
    }

    void setDamping (float value) noexcept
    {
        if (! std::isfinite (value))
            return;

        damping = std::clamp (value, 0.0f, 1.0f);
        updateDecayTargets();
    }

    void setBrightness (float value) noexcept
    {
        if (! std::isfinite (value))
            return;

        brightness = std::clamp (value, 0.0f, 1.0f);
        targetFilter = 0.48f - 0.43f * brightness;
    }

    void noteOn (int midiNote, float velocity) noexcept
    {
        reset();
        if (delayLine.empty() || midiNote < 0 || midiNote > 127
            || ! std::isfinite (velocity) || velocity <= 0.0f)
            return;

        frequency = 440.0 * std::exp2 ((midiNote - 69) / 12.0);
        if (frequency >= sampleRate * 0.45)
            return;

        // Compensate approximately for the phase delay of the loop filter.
        delaySamples = std::clamp (sampleRate / frequency - targetFilter,
                                   2.0, static_cast<double> (delayLine.size() - 3));
        filterAmount = targetFilter;
        updateDecayTargets();
        feedback = targetFeedback;
        writeIndex = 0;

        const auto excitationLength = static_cast<std::size_t> (std::ceil (delaySamples)) + 2;
        const auto start = delayLine.size() - excitationLength;
        const float amplitude = std::clamp (velocity, 0.0f, 1.0f) * 0.7f;
        float smoothedNoise = 0.0f;
        double mean = 0.0;

        for (std::size_t i = start; i < delayLine.size(); ++i)
        {
            const float noise = nextNoise();
            smoothedNoise += (0.2f + 0.8f * brightness) * (noise - smoothedNoise);
            delayLine[i] = smoothedNoise * amplitude;
            mean += delayLine[i];
        }

        mean /= static_cast<double> (excitationLength);
        for (std::size_t i = start; i < delayLine.size(); ++i)
            delayLine[i] -= static_cast<float> (mean);

        estimatedLevel = amplitude;
        active = true;
    }

    void noteOff() noexcept
    {
        if (active)
            releasing = true;
    }

    bool isActive() const noexcept { return active; }

    float renderSample() noexcept
    {
        if (! active)
            return 0.0f;

        filterAmount += smoothing * (targetFilter - filterAmount);
        feedback += smoothing * (targetFeedback - feedback);

        double readPosition = static_cast<double> (writeIndex) - delaySamples;
        if (readPosition < 0.0)
            readPosition += static_cast<double> (delayLine.size());

        const auto first = static_cast<std::size_t> (readPosition);
        const auto second = (first + 1) % delayLine.size();
        const float fraction = static_cast<float> (readPosition - static_cast<double> (first));
        const float delayed = delayLine[first] + fraction * (delayLine[second] - delayLine[first]);
        const float filtered = delayed + filterAmount * (previousDelayed - delayed);
        previousDelayed = delayed;

        delayLine[writeIndex] = filtered * feedback;
        if (++writeIndex == delayLine.size())
            writeIndex = 0;

        if (releasing)
            releaseGain *= releaseMultiplier;

        estimatedLevel *= levelMultiplier;
        if (releasing)
            estimatedLevel *= releaseMultiplier;

        const float output = delayed * releaseGain;
        if (estimatedLevel < 0.00001f)
            reset();

        return output;
    }

private:
    void updateDecayTargets() noexcept
    {
        if (sampleRate <= 0.0 || frequency <= 0.0)
            return;

        const double decaySeconds = 12.0 * std::exp (-4.4 * static_cast<double> (damping));
        targetFeedback = static_cast<float> (std::exp (-1.0 / (decaySeconds * frequency)));
        levelMultiplier = static_cast<float> (std::exp (-1.0 / (decaySeconds * sampleRate)));
    }

    float nextNoise() noexcept
    {
        randomState ^= randomState << 13;
        randomState ^= randomState >> 17;
        randomState ^= randomState << 5;
        return static_cast<float> (randomState >> 8) * (2.0f / 16777215.0f) - 1.0f;
    }

    std::vector<float> delayLine;
    std::size_t writeIndex = 0;
    double sampleRate = 0.0;
    double frequency = 0.0;
    double delaySamples = 2.0;
    float damping = 0.35f;
    float brightness = 0.65f;
    float filterAmount = 0.2f;
    float targetFilter = 0.2005f;
    float feedback = 0.99f;
    float targetFeedback = 0.99f;
    float previousDelayed = 0.0f;
    float smoothing = 0.0f;
    float releaseMultiplier = 0.0f;
    float releaseGain = 1.0f;
    float estimatedLevel = 0.0f;
    float levelMultiplier = 1.0f;
    std::uint32_t randomState = 0x6D2B79F5u;
    bool active = false;
    bool releasing = false;
};
