#pragma once

#include "SampleBankMapping.h"
#include <atomic>

// One immutable bank pair is shared by all processor instances.
class SampleBankService final : private juce::Thread
{
public:
    enum class Status { idle, loading, ready, primaryOnly, missing, failed };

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
        return current == Status::ready || current == Status::primaryOnly;
    }

    // Call only after isReady(). Neither bank changes after publication.
    const SampleLibrary& getLibrary (int instrument) const noexcept
    {
        return instrument == 1 && getStatus() == Status::ready ? secondary : primary;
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
                              .getChildFile ("Velvet String Studio").getChildFile ("SampleBank");
        const auto maps = root.getChildFile ("Maps");
        const auto firstMap = maps.getChildFile ("primary.sfz");
        if (! firstMap.existsAsFile())
        {
            status.store (Status::missing, std::memory_order_release);
            return;
        }

        constexpr std::size_t limit = std::size_t { 2 } * 1024 * 1024 * 1024;
        std::vector<SampleLibrary::Zone> zones;
        juce::String error;
        if (! SampleBankMapping::readRegionMap (firstMap, root, zones, error)
            || ! primary.load (zones, limit, error, &cancelled))
        {
            status.store (Status::failed, std::memory_order_release);
            return;
        }

        zones.clear();
        const auto secondMap = maps.getChildFile ("secondary.sfz");
        if (! SampleBankMapping::readRegionMap (secondMap, root, zones, error)
            || ! secondary.load (zones, limit - primary.getDecodedBytes(), error, &cancelled))
        {
            status.store (Status::primaryOnly, std::memory_order_release);
            return;
        }

        status.store (Status::ready, std::memory_order_release);
    }

    SampleLibrary primary, secondary;
    std::atomic<Status> status { Status::idle };
    std::atomic<bool> cancelled { false };
};
