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

    bool noteOn (const SampleLibrary::Sample* sample, int midiNote, float velocity,
                 float palmMute = 0.0f) noexcept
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
        baseIncrement = step;
        muteAmount = std::isfinite (palmMute) ? std::clamp (palmMute, 0.0f, 1.0f) : 0.0f;
        muteEnvelope = 1.0f;
        muteMultiplier = muteAmount > 0.001f
            ? static_cast<float> (std::exp (-muteAmount * muteAmount / (sampleRate * 0.035)))
            : 1.0f;
        const double cutoff = 16000.0 - 12500.0 * muteAmount;
        muteFilter = static_cast<float> (1.0 - std::exp (-6.283185307179586 * cutoff / sampleRate));
        muteLeft = muteRight = 0.0f;
        vibratoPhase = 0.0;
        bendCurrent = bendTarget;
        vibratoAmount = vibratoTarget;
        vibratoRate = rateTarget;
        glideRatio = 1.0;
        noiseEnvelope = 0.0f;
        gain = std::clamp (velocity, 0.0f, 1.0f);
        attackStep = static_cast<float> (1.0 / std::max (1.0, sampleRate * 0.0005));
        endFadeFrames = std::max (1.0, sampleRate * 0.004 * increment);
        return true;
    }

    void setExpression (float bendSemitones, float vibratoDepth, float rateHz) noexcept
    {
        if (std::isfinite (bendSemitones) && bendSemitones != lastBend)
        {
            lastBend = std::clamp (bendSemitones, -24.0f, 24.0f);
            bendTarget = std::exp2 (static_cast<double> (lastBend) / 12.0);
        }
        vibratoTarget = std::isfinite (vibratoDepth) ? std::clamp (vibratoDepth, 0.0f, 1.0f) : 0.0f;
        rateTarget = std::isfinite (rateHz) ? std::clamp (rateHz, 2.0f, 10.0f) : 5.0f;
    }

    void setTransition (float semitones, float seconds, float legato, float noise) noexcept
    {
        const float distance = std::isfinite (semitones) ? std::clamp (semitones, -12.0f, 12.0f) : 0.0f;
        const float time = std::isfinite (seconds) ? std::clamp (seconds, 0.005f, 0.3f) : 0.02f;
        const float soft = std::isfinite (legato) ? std::clamp (legato, 0.0f, 1.0f) : 0.0f;
        glideRatio = std::exp2 (static_cast<double> (distance) / 12.0);
        glideStep = 1.0 - std::exp (-1.0 / (sampleRate * time));
        attackStep = static_cast<float> (1.0 / std::max (1.0, sampleRate * (0.0005 + 0.009 * soft)));
        noiseEnvelope = std::isfinite (noise) ? std::clamp (noise, 0.0f, 1.0f) : 0.0f;
        noiseDecay = static_cast<float> (std::exp (-1.0 / (sampleRate * 0.009)));
        noiseFilter = 0.0f;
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
        float l = interpolate (leftData, frameCount, index, fraction);
        float r = interpolate (rightData, frameCount, index, fraction);
        muteLeft += muteFilter * (l - muteLeft);
        muteRight += muteFilter * (r - muteRight);
        l += 0.8f * muteAmount * (muteLeft - l);
        r += 0.8f * muteAmount * (muteRight - r);
        float fret = 0.0f;
        if (noiseEnvelope > 0.0001f)
        {
            noiseState ^= noiseState << 13;
            noiseState ^= noiseState >> 17;
            noiseState ^= noiseState << 5;
            const float white = static_cast<float> (noiseState >> 8) * (2.0f / 16777215.0f) - 1.0f;
            noiseFilter += 0.36f * (white - noiseFilter);
            fret = 0.035f * noiseEnvelope * (white - noiseFilter);
            noiseEnvelope *= noiseDecay;
        }
        left = (l + fret) * amplitude * muteEnvelope;
        right = (r + fret) * amplitude * muteEnvelope;
        muteEnvelope *= muteMultiplier;

        if (releasing)
            gain *= releaseMultiplier;

        bendCurrent += 0.002 * (bendTarget - bendCurrent);
        vibratoAmount += 0.002f * (vibratoTarget - vibratoAmount);
        vibratoRate += 0.002f * (rateTarget - vibratoRate);
        const double vibrato = vibratoAmount > 0.0f
            ? 1.0 + 0.0201 * vibratoAmount * std::sin (vibratoPhase) : 1.0;
        glideRatio += glideStep * (1.0 - glideRatio);
        increment = baseIncrement * bendCurrent * vibrato * glideRatio;
        vibratoPhase += 6.283185307179586 * vibratoRate / sampleRate;
        if (vibratoPhase >= 6.283185307179586) vibratoPhase -= 6.283185307179586;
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
    double baseIncrement = 1.0;
    double bendCurrent = 1.0, bendTarget = 1.0, vibratoPhase = 0.0;
    float lastBend = 0.0f, vibratoAmount = 0.0f, vibratoRate = 5.0f;
    float vibratoTarget = 0.0f, rateTarget = 5.0f;
    double glideRatio = 1.0, glideStep = 1.0;
    float noiseEnvelope = 0.0f, noiseDecay = 0.0f, noiseFilter = 0.0f;
    unsigned int noiseState = 0x529ba321u;
    float muteAmount = 0.0f, muteEnvelope = 1.0f, muteMultiplier = 1.0f;
    float muteFilter = 1.0f, muteLeft = 0.0f, muteRight = 0.0f;
    double endFadeFrames = 1.0;
    float gain = 0.0f;
    float attackGain = 0.0f;
    float attackStep = 1.0f;
    float releaseSeconds = 0.08f;
    float releaseMultiplier = 0.0f;
    bool releasing = false;
};
