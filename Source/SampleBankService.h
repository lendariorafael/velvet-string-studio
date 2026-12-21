#pragma once

#include "SampleBankMapping.h"
#include <array>
#include <atomic>

// The banks are loaded off the audio thread and shared by all instances.
class SampleBankService final : private juce::Thread
{
public:
    enum class Status { idle, loading, ready, partial, missing, failed };

    SampleBankService() : juce::Thread ("Sample bank loader") {}
    ~SampleBankService() override
    {
        cancelled.store (true, std::memory_order_relaxed);
        stopThread (-1);
    }

    void start()
    {
        auto expected = Status::idle;
        if (status.compare_exchange_strong (expected, Status::loading))
            if (! startThread())
                status.store (Status::failed, std::memory_order_release);
    }

    Status getStatus() const noexcept { return status.load (std::memory_order_acquire); }
    bool isReady() const noexcept
    {
        const auto current = getStatus();
        return current == Status::ready || current == Status::partial;
    }

    bool hasInstrument (int index) const noexcept
    {
        return isReady() && index >= 0 && index < 4 && loaded[static_cast<std::size_t> (index)];
    }

    const SampleLibrary& getLibrary (int index) const noexcept
    {
        return banks[static_cast<std::size_t> (hasInstrument (index) ? index : 0)];
    }

private:
    void run() override
    {
        try { loadBanks(); }
        catch (...) { status.store (Status::failed, std::memory_order_release); }
    }

    void loadBanks()
    {
        const auto root = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                              .getChildFile ("Velvet String Studio").getChildFile ("SampleBankV2");
        const auto maps = root.getChildFile ("Maps");
        constexpr const char* names[] { "primary.sfz", "secondary.sfz", "nylon.sfz", "steel.sfz" };
        constexpr std::size_t limit = std::size_t { 4 } * 1024 * 1024 * 1024;
        std::size_t remaining = limit;
        if (! maps.getChildFile (names[0]).existsAsFile())
        {
            status.store (Status::missing, std::memory_order_release);
            return;
        }

        bool complete = true;
        for (std::size_t i = 0; i < banks.size(); ++i)
        {
            std::vector<SampleLibrary::Zone> zones;
            juce::String error;
            loaded[i] = SampleBankMapping::readRegionMap (maps.getChildFile (names[i]), root, zones, error)
                        && banks[i].load (zones, remaining, error, &cancelled);
            if (! loaded[i])
            {
                if (i == 0)
                {
                    status.store (Status::failed, std::memory_order_release);
                    return;
                }
                complete = false;
            }
            else
                remaining -= banks[i].getDecodedBytes();
        }
        status.store (complete ? Status::ready : Status::partial, std::memory_order_release);
    }

    std::array<SampleLibrary, 4> banks;
    std::array<bool, 4> loaded {};
    std::atomic<Status> status { Status::idle };
    std::atomic<bool> cancelled { false };
};
