#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

// Load and clear the library outside the audio callback.
// Once published to a renderer, keep the library unchanged until rendering stops.
class SampleLibrary final
{
public:
    struct Zone
    {
        juce::File file;
        int rootNote = 60;
        int lowNote = 0;
        int highNote = 127;
        int lowVelocity = 1;
        int highVelocity = 127;
    };

    struct Sample
    {
        Zone zone;
        juce::AudioBuffer<float> audio;
        double sampleRate = 0.0;
    };

    // Replace the current bank only if every zone loads successfully.
    // The byte limit covers decoded sample data, excluding object overhead.
    bool load (const std::vector<Zone>& zones, std::size_t byteLimit, juce::String& error,
               const std::atomic<bool>* cancel = nullptr)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();

        std::vector<std::unique_ptr<Sample>> loaded;
        std::size_t loadedBytes = 0;
        loaded.reserve (zones.size());

        if (zones.empty())
        {
            error = "No sample zones supplied.";
            return false;
        }

        for (const auto& zone : zones)
        {
            if (cancel != nullptr && cancel->load (std::memory_order_relaxed))
            {
                error = "Sample loading cancelled.";
                return false;
            }

            if (! validZone (zone))
            {
                error = "Invalid note or velocity range.";
                return false;
            }

            std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (zone.file));
            if (reader == nullptr)
            {
                error = "Cannot read sample: " + zone.file.getFileName();
                return false;
            }

            if (! std::isfinite (reader->sampleRate) || reader->sampleRate <= 0.0
                || reader->lengthInSamples <= 0
                || reader->lengthInSamples > std::numeric_limits<int>::max()
                || reader->numChannels < 1 || reader->numChannels > 2)
            {
                error = "Unsupported sample format: " + zone.file.getFileName();
                return false;
            }

            const auto frames = static_cast<std::uint64_t> (reader->lengthInSamples);
            const auto channels = static_cast<std::uint64_t> (reader->numChannels);
            const auto bytes = frames * channels * sizeof (float);
            if (bytes > static_cast<std::uint64_t> (byteLimit - loadedBytes))
            {
                error = "Decoded sample data exceeds the memory limit.";
                return false;
            }

            auto sample = std::make_unique<Sample>();
            sample->zone = zone;
            sample->sampleRate = reader->sampleRate;
            sample->audio.setSize (static_cast<int> (channels), static_cast<int> (frames));
            if (! reader->read (&sample->audio, 0, static_cast<int> (frames), 0, true, true))
            {
                error = "Cannot decode sample: " + zone.file.getFileName();
                return false;
            }

            loadedBytes += static_cast<std::size_t> (bytes);
            loaded.push_back (std::move (sample));
        }

        samples.swap (loaded);
        decodedBytes = loadedBytes;
        error.clear();
        return true;
    }

    void clear()
    {
        samples.clear();
        decodedBytes = 0;
    }

    // No allocation. Variation cycles through matching zones in load order.
    // The returned pointer remains valid until the next successful load or clear.
    const Sample* select (int note, int velocity, std::uint32_t variation) const noexcept
    {
        if (note < 0 || note > 127 || velocity < 1 || velocity > 127)
            return nullptr;

        const Sample* best = nullptr;
        int bestScore = std::numeric_limits<int>::max();
        for (const auto& sample : samples)
        {
            const auto& zone = sample->zone;
            if (note < zone.lowNote || note > zone.highNote
                || velocity < zone.lowVelocity || velocity > zone.highVelocity)
                continue;

            const int pitchDistance = std::abs (note - zone.rootNote);
            const int layerDistance = std::abs (2 * velocity - zone.lowVelocity - zone.highVelocity);
            const int score = pitchDistance * 256 + layerDistance;
            if (score < bestScore)
            {
                best = sample.get();
                bestScore = score;
            }
        }

        if (best == nullptr)
            return nullptr;

        const auto sameLayer = [best, note, velocity] (const Sample& sample) noexcept
        {
            const auto& zone = sample.zone;
            return note >= zone.lowNote && note <= zone.highNote
                && velocity >= zone.lowVelocity && velocity <= zone.highVelocity
                && zone.rootNote == best->zone.rootNote
                && zone.lowVelocity == best->zone.lowVelocity
                && zone.highVelocity == best->zone.highVelocity;
        };

        std::size_t count = 0;
        for (const auto& sample : samples)
            if (sameLayer (*sample))
                ++count;

        if (count == 0)
            return nullptr;

        std::size_t index = static_cast<std::size_t> (variation) % count;
        for (const auto& sample : samples)
            if (sameLayer (*sample) && index-- == 0)
                return sample.get();

        return best;
    }

    std::size_t size() const noexcept { return samples.size(); }
    std::size_t getDecodedBytes() const noexcept { return decodedBytes; }

private:
    static bool validZone (const Zone& zone) noexcept
    {
        return zone.rootNote >= 0 && zone.rootNote <= 127
            && zone.lowNote >= 0 && zone.highNote <= 127 && zone.lowNote <= zone.highNote
            && zone.lowVelocity >= 1 && zone.highVelocity <= 127
            && zone.lowVelocity <= zone.highVelocity;
    }

    std::vector<std::unique_ptr<Sample>> samples;
    std::size_t decodedBytes = 0;
};
