#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// A monophonic plucked-string waveguide voice.
// Prepare its storage before calling noteOn or renderSample.
class PluckedStringVoice final
{
public:
    void prepare (double newSampleRate)
    {
        reset();
        if (! std::isfinite (newSampleRate) || newSampleRate <= 0.0)
        {
            sampleRate = 0.0;
            delayLine.clear();
            excitation.clear();
            return;
        }

        sampleRate = newSampleRate;
        // MIDI note 0 is approximately 8.18 Hz.
        const auto capacity = static_cast<std::size_t> (std::ceil (sampleRate / 8.0)) + 8;
        delayLine.assign (capacity, 0.0f);
        excitation.assign (capacity, 0.0f);
        smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.02 * sampleRate)));
        releaseMultiplier = static_cast<float> (std::exp (-1.0 / (0.08 * sampleRate)));
    }

    void reset() noexcept
    {
        active = false;
        releasing = false;
        writeIndex = 0;
        previousDelayed = 0.0f;
        releaseGain = 1.0f;
        estimatedLevel = 0.0f;
        attackGain = 0.0f;
    }

    void setDamping (float value) noexcept
    {
        if (! std::isfinite (value))
            return;

        const float next = std::clamp (value, 0.0f, 1.0f);
        if (next == damping)
            return;

        damping = next;
        updateDecayTargets();
    }

    void setBrightness (float value) noexcept
    {
        if (! std::isfinite (value))
            return;

        brightness = std::clamp (value, 0.0f, 1.0f);
        targetFilter = 0.48f - 0.43f * brightness;
    }

    // Positions are fractions of the vibrating string length.
    // Pick position takes effect on the next note.
    void setPickPosition (float value) noexcept
    {
        if (std::isfinite (value))
            pickPosition = std::clamp (value, 0.05f, 0.45f);
    }

    void setPickupPosition (float value) noexcept
    {
        if (! std::isfinite (value))
            return;

        targetPickupPosition = std::clamp (value, 0.05f, 0.45f);
        targetPickupGain = pickupNormalisation (targetPickupPosition);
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

        // Compensate approximately for the loop filter's phase delay.
        delaySamples = std::clamp (sampleRate / frequency - targetFilter,
                                   2.0, static_cast<double> (delayLine.size() - 3));
        filterAmount = targetFilter;
        pickupPosition = targetPickupPosition;
        pickupGain = targetPickupGain;
        updateDecayTargets();
        feedback = targetFeedback;

        const float strength = std::clamp (velocity, 0.0f, 1.0f);
        const float amplitude = 0.7f * std::pow (strength, 0.8f);
        const float noiseColour = std::clamp (0.12f + 0.55f * brightness + 0.33f * strength,
                                              0.0f, 1.0f);
        const auto length = static_cast<std::size_t> (std::ceil (delaySamples)) + 2;
        const auto start = delayLine.size() - length;
        const auto offset = std::clamp (static_cast<std::size_t> (pickPosition * delaySamples),
                                       std::size_t { 1 }, length - 1);

        float noiseState = 0.0f;
        for (std::size_t i = 0; i < length; ++i)
        {
            noiseState += noiseColour * (nextNoise() - noiseState);
            excitation[i] = noiseState;
        }

        // A shifted copy shapes the initial displacement at the pick position.
        double mean = 0.0;
        for (std::size_t i = 0; i < length; ++i)
        {
            const auto shifted = (i + length - offset) % length;
            const float sample = amplitude * (excitation[i] - 0.8f * excitation[shifted]);
            delayLine[start + i] = sample;
            mean += sample;
        }

        mean /= static_cast<double> (length);
        for (std::size_t i = start; i < delayLine.size(); ++i)
            delayLine[i] -= static_cast<float> (mean);

        const double attackSeconds = 0.0004 + 0.002 * (1.0 - strength);
        attackStep = static_cast<float> (1.0 / (attackSeconds * sampleRate));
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
        pickupPosition += smoothing * (targetPickupPosition - pickupPosition);
        pickupGain += smoothing * (targetPickupGain - pickupGain);

        const float delayed = readDelay (delaySamples);
        const float pickupTap = readDelay (delaySamples * (1.0 - pickupPosition));
        const float filtered = delayed + filterAmount * (previousDelayed - delayed);
        previousDelayed = delayed;
        delayLine[writeIndex] = filtered * feedback;
        if (++writeIndex == delayLine.size())
            writeIndex = 0;

        attackGain = std::min (1.0f, attackGain + attackStep);
        if (releasing)
            releaseGain *= releaseMultiplier;

        estimatedLevel *= levelMultiplier;
        if (releasing)
            estimatedLevel *= releaseMultiplier;

        // The spatial difference shapes the pickup's harmonic response.
        const float output = (delayed - 0.65f * pickupTap) * pickupGain
                           * attackGain * releaseGain;
        if (estimatedLevel < 0.00001f)
            reset();

        return output;
    }

private:
    static float pickupNormalisation (float position) noexcept
    {
        constexpr double pi = 3.14159265358979323846;
        constexpr double tapAmount = 0.65;
        const double sine = std::sin (pi * static_cast<double> (position));
        const double magnitude = std::sqrt ((1.0 - tapAmount) * (1.0 - tapAmount)
                                           + 4.0 * tapAmount * sine * sine);
        return static_cast<float> (1.0 / magnitude);
    }

    float readDelay (double delay) const noexcept
    {
        double position = static_cast<double> (writeIndex) - delay;
        if (position < 0.0)
            position += static_cast<double> (delayLine.size());

        const auto first = static_cast<std::size_t> (position);
        const auto second = (first + 1) % delayLine.size();
        const float fraction = static_cast<float> (position - static_cast<double> (first));
        return delayLine[first] + fraction * (delayLine[second] - delayLine[first]);
    }

    void updateDecayTargets() noexcept
    {
        if (sampleRate <= 0.0 || frequency <= 0.0)
            return;

        // Higher notes lose energy faster.
        const double registerFactor = std::pow (std::clamp (frequency / 440.0, 0.125, 8.0), -0.18);
        const double decaySeconds = 12.0 * std::exp (-4.4 * static_cast<double> (damping))
                                  * registerFactor;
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
    std::vector<float> excitation;
    std::size_t writeIndex = 0;
    double sampleRate = 0.0;
    double frequency = 0.0;
    double delaySamples = 2.0;
    float damping = 0.35f;
    float brightness = 0.65f;
    float pickPosition = 0.23f;
    float pickupPosition = 0.22f;
    float targetPickupPosition = 0.22f;
    float pickupGain = 1.0f;
    float targetPickupGain = pickupNormalisation (0.22f);
    float filterAmount = 0.2f;
    float targetFilter = 0.2005f;
    float feedback = 0.99f;
    float targetFeedback = 0.99f;
    float previousDelayed = 0.0f;
    float smoothing = 0.0f;
    float releaseMultiplier = 0.0f;
    float releaseGain = 1.0f;
    float attackGain = 0.0f;
    float attackStep = 1.0f;
    float estimatedLevel = 0.0f;
    float levelMultiplier = 1.0f;
    std::uint32_t randomState = 0x6D2B79F5u;
    bool active = false;
    bool releasing = false;
};
