#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

// Stereo tone, modulation, tempo-synchronised delay and room processing.
// All storage is prepared before processing starts.
class StudioEffects final
{
public:
    void prepare (double newSampleRate, int maxBlockSize)
    {
        sampleRate = std::isfinite (newSampleRate) && newSampleRate > 0.0 ? newSampleRate : 44100.0;
        chorusLine.assign (static_cast<std::size_t> (std::ceil (sampleRate * 0.05)) + 4, {});
        delayLine.assign (static_cast<std::size_t> (std::ceil (sampleRate * 4.0)) + 4, {});
        dry.setSize (2, std::max (1, maxBlockSize));
        chorusWrite = delayWrite = 0;
        phase = 0.0;
        delayFrames = sampleRate * 0.375;
        lowpass = {};
        tonePole = 0.0f;
        smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.02 * sampleRate)));
        chorusAmount.reset (sampleRate, 0.02);
        delayAmount.reset (sampleRate, 0.02);
        mixAmount.reset (sampleRate, 0.02);
        chorusAmount.setCurrentAndTargetValue (0.22f);
        delayAmount.setCurrentAndTargetValue (0.18f);
        mixAmount.setCurrentAndTargetValue (0.75f);
        room.setSampleRate (sampleRate);
        room.reset();
    }

    void reset()
    {
        for (auto& frame : chorusLine) frame = {};
        for (auto& frame : delayLine) frame = {};
        lowpass = {};
        chorusWrite = delayWrite = 0;
        phase = 0.0;
        room.reset();
    }

    void process (juce::AudioBuffer<float>& buffer, double bpm, float brightness,
                  float chorus, float delay, float reverb, float mix)
    {
        if (chorusLine.empty() || delayLine.empty() || buffer.getNumChannels() < 1)
            return;

        const int channels = std::min (2, buffer.getNumChannels());
        const int total = buffer.getNumSamples();
        const float cutoff = 1800.0f + 8000.0f * amount (brightness);
        const float targetPole = static_cast<float> (std::exp (-6.283185307179586 * cutoff / sampleRate));
        chorusAmount.setTargetValue (amount (chorus));
        delayAmount.setTargetValue (amount (delay));
        mixAmount.setTargetValue (amount (mix));

        if (! std::isfinite (bpm) || bpm <= 0.0)
            bpm = 120.0;
        const double targetDelay = std::clamp (sampleRate * 45.0 / std::clamp (bpm, 20.0, 300.0),
                                               1.0, static_cast<double> (delayLine.size() - 2));

        juce::Reverb::Parameters roomParameters;
        roomParameters.roomSize = 0.72f;
        roomParameters.damping = 0.55f;
        roomParameters.width = 0.88f;
        roomParameters.dryLevel = 1.0f;
        roomParameters.wetLevel = 0.50f * amount (reverb);
        roomParameters.freezeMode = 0.0f;
        room.setParameters (roomParameters);

        for (int offset = 0; offset < total;)
        {
            const int count = std::min (dry.getNumSamples(), total - offset);
            auto* left = buffer.getWritePointer (0, offset);
            auto* right = channels == 2 ? buffer.getWritePointer (1, offset) : nullptr;
            auto* dryLeft = dry.getWritePointer (0);
            auto* dryRight = dry.getWritePointer (1);

            for (int i = 0; i < count; ++i)
            {
                tonePole += smoothing * (targetPole - tonePole);
                delayFrames += static_cast<double> (smoothing) * (targetDelay - delayFrames);
                const float chorusLevel = chorusAmount.getNextValue();
                const float delayLevel = delayAmount.getNextValue();
                const float inputLeft = left[i];
                const float inputRight = right != nullptr ? right[i] : inputLeft;
                lowpass[0] += (1.0f - tonePole) * (inputLeft - lowpass[0]);
                lowpass[1] += (1.0f - tonePole) * (inputRight - lowpass[1]);
                dryLeft[i] = lowpass[0];
                dryRight[i] = lowpass[1];

                const double modulation = std::sin (phase);
                const double chorusDelayLeft = sampleRate * (0.013 + 0.0032 * modulation);
                const double chorusDelayRight = sampleRate * (0.013 - 0.0032 * modulation);
                const float chorusLeft = tap (chorusLine, chorusWrite, chorusDelayLeft, 0);
                const float chorusRight = tap (chorusLine, chorusWrite, chorusDelayRight, 1);
                chorusLine[chorusWrite] = { lowpass[0], lowpass[1] };
                if (++chorusWrite == chorusLine.size()) chorusWrite = 0;

                const float modLeft = lowpass[0] + 0.55f * chorusLevel * (chorusLeft - lowpass[0]);
                const float modRight = lowpass[1] + 0.55f * chorusLevel * (chorusRight - lowpass[1]);
                const float echoLeft = tap (delayLine, delayWrite, delayFrames, 0);
                const float echoRight = tap (delayLine, delayWrite, delayFrames, 1);
                delayLine[delayWrite] = { modLeft + 0.28f * echoRight, modRight + 0.28f * echoLeft };
                if (++delayWrite == delayLine.size()) delayWrite = 0;

                left[i] = modLeft + delayLevel * echoLeft;
                if (right != nullptr) right[i] = modRight + delayLevel * echoRight;
                phase += 6.283185307179586 * 0.32 / sampleRate;
                if (phase >= 6.283185307179586) phase -= 6.283185307179586;
            }

            if (right != nullptr) room.processStereo (left, right, count);
            else room.processMono (left, count);

            for (int i = 0; i < count; ++i)
            {
                const float wet = mixAmount.getNextValue();
                left[i] = dryLeft[i] + wet * (left[i] - dryLeft[i]);
                if (right != nullptr) right[i] = dryRight[i] + wet * (right[i] - dryRight[i]);
            }
            offset += count;
        }
    }

private:
    static float amount (float value) noexcept
    {
        return std::isfinite (value) ? std::clamp (value, 0.0f, 1.0f) : 0.0f;
    }

    static float tap (const std::vector<std::array<float, 2>>& line, std::size_t write,
                      double delay, std::size_t channel) noexcept
    {
        delay = std::clamp (delay, 1.0, static_cast<double> (line.size() - 2));
        double position = static_cast<double> (write) - delay;
        if (position < 0.0) position += static_cast<double> (line.size());
        const auto a = static_cast<std::size_t> (position);
        const auto b = (a + 1) % line.size();
        const float fraction = static_cast<float> (position - static_cast<double> (a));
        return line[a][channel] + fraction * (line[b][channel] - line[a][channel]);
    }

    std::vector<std::array<float, 2>> chorusLine, delayLine;
    juce::AudioBuffer<float> dry;
    juce::Reverb room;
    juce::SmoothedValue<float> chorusAmount, delayAmount, mixAmount;
    std::array<float, 2> lowpass {};
    std::size_t chorusWrite = 0, delayWrite = 0;
    double sampleRate = 44100.0, phase = 0.0, delayFrames = 16537.5;
    float smoothing = 0.0f, tonePole = 0.0f;
};
