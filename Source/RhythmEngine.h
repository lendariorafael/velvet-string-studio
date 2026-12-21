#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

// Sample-accurate, allocation-free note scheduler for held MIDI chords.
class RhythmEngine final
{
public:
    void prepare (double rate) noexcept
    {
        sampleRate = std::isfinite (rate) && rate > 0.0 ? rate : 44100.0;
        reset();
    }

    void reset() noexcept
    {
        for (auto& channel : held) channel.fill (0.0f);
        eventCount = 0;
        untilTick = elapsed = 0;
        step = 0;
        fraction = 0.0;
    }

    void hold (int note, int channel, float velocity) noexcept
    {
        if (valid (note, channel))
        {
            const bool wasEmpty = ! hasHeldNotes();
            held[static_cast<std::size_t> (channel - 1)][static_cast<std::size_t> (note)] = velocity;
            if (wasEmpty) { untilTick = 0; step = 0; }
        }
    }

    void release (int note, int channel) noexcept
    {
        if (valid (note, channel))
            held[static_cast<std::size_t> (channel - 1)][static_cast<std::size_t> (note)] = 0.0f;
        if (! hasHeldNotes()) untilTick = 0;
    }

    void clearChannel (int channel) noexcept
    {
        if (channel >= 1 && channel <= 16)
            held[static_cast<std::size_t> (channel - 1)].fill (0.0f);
        if (! hasHeldNotes()) untilTick = 0;
    }

    void setTempo (double bpm, int division) noexcept
    {
        tempo = std::isfinite (bpm) ? std::clamp (bpm, 20.0, 300.0) : 120.0;
        subdivision = std::clamp (division, 0, 3);
    }

    template <typename Render, typename Start, typename Stop>
    void render (int start, int count, int mode, Render&& renderAudio, Start&& noteOn, Stop&& noteOff)
    {
        int cursor = 0;
        while (cursor < count)
        {
            if (untilTick <= 0)
            {
                for (std::size_t i = 0; i < eventCount; ++i)
                    if (events[i].started && ! events[i].ended)
                        noteOff (events[i].note, events[i].channel);
                makeStep (mode);
                elapsed = 0;
            }

            int next = untilTick;
            for (std::size_t i = 0; i < eventCount; ++i)
            {
                auto& event = events[i];
                if (! event.started && event.begin <= elapsed)
                {
                    noteOn (event.note, event.channel, event.velocity);
                    event.started = true;
                }
                if (event.started && ! event.ended && event.end <= elapsed)
                {
                    noteOff (event.note, event.channel);
                    event.ended = true;
                }
                if (! event.started) next = std::min (next, event.begin - elapsed);
                else if (! event.ended) next = std::min (next, event.end - elapsed);
            }

            const int length = std::min (count - cursor, std::max (1, next));
            renderAudio (start + cursor, length);
            cursor += length;
            elapsed += length;
            untilTick -= length;
        }
    }

private:
    static constexpr std::size_t maxChord = 16;
    struct Event
    {
        int note = 0, channel = 1, begin = 0, end = 1;
        float velocity = 0.0f;
        bool started = false, ended = false;
    };
    struct HeldNote { int note = 0, channel = 1; float velocity = 0.0f; };

    static bool valid (int note, int channel) noexcept
    {
        return note >= 0 && note < 128 && channel >= 1 && channel <= 16;
    }

    bool hasHeldNotes() const noexcept
    {
        for (const auto& channel : held)
            for (float velocity : channel)
                if (velocity > 0.0f) return true;
        return false;
    }

    void makeStep (int mode) noexcept
    {
        constexpr double beats[] { 1.0, 0.5, 0.75, 0.25 };
        const double exact = sampleRate * 60.0 / tempo * beats[subdivision] + fraction;
        const int duration = std::max (1, static_cast<int> (exact));
        fraction = exact - static_cast<double> (duration);
        untilTick = duration;
        eventCount = 0;

        std::array<HeldNote, maxChord> notes {};
        std::size_t count = 0;
        for (int note = 0; note < 128 && count < maxChord; ++note)
            for (int channel = 0; channel < 16 && count < maxChord; ++channel)
            {
                const float velocity = held[static_cast<std::size_t> (channel)][static_cast<std::size_t> (note)];
                if (velocity > 0.0f) notes[count++] = { note, channel + 1, velocity };
            }

        const auto currentStep = step++;
        if (count == 0) return;

        if (mode == 1)
        {
            const auto& note = notes[currentStep % count];
            events[0] = { note.note, note.channel, 0, std::max (1, duration * 4 / 5),
                          note.velocity, false, false };
            eventCount = 1;
            return;
        }

        // Two eight-step strumming patterns with alternating stroke direction.
        constexpr unsigned patterns[] { 0xadu, 0xb5u };
        const unsigned mask = patterns[mode == 2 ? 0 : 1];
        if ((mask & (1u << (currentStep % 8))) == 0) return;

        const bool upward = (currentStep % 2) != 0;
        const int spacing = std::max (1, std::min (static_cast<int> (sampleRate * 0.012),
                                                   duration / static_cast<int> (count + 3)));
        const int end = std::max (1, duration * 4 / 5);
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& note = notes[upward ? count - 1 - i : i];
            const int begin = std::min (end - 1, static_cast<int> (i) * spacing);
            const float accent = currentStep % 4 == 0 ? 1.0f : 0.84f;
            events[eventCount++] = { note.note, note.channel, begin, end,
                                     std::clamp (note.velocity * accent, 0.0f, 1.0f), false, false };
        }
    }

    std::array<std::array<float, 128>, 16> held {};
    std::array<Event, maxChord> events {};
    std::size_t eventCount = 0, step = 0;
    double sampleRate = 44100.0, tempo = 120.0, fraction = 0.0;
    int subdivision = 1, untilTick = 0, elapsed = 0;
};
