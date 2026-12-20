#pragma once

#include "SampleLibrary.h"
#include <algorithm>
#include <utility>
#include <vector>

// Reads flat region maps containing sample, key, velocity and sequence fields.
// Full instrument programs, includes and synthesis opcodes are not interpreted.
class SampleBankMapping final
{
public:
    static bool readRegionMap (const juce::File& mapFile, const juce::File& bankRoot,
                               std::vector<SampleLibrary::Zone>& destination,
                               juce::String& error)
    {
        if (! mapFile.existsAsFile())
        {
            error = "Region map not found.";
            return false;
        }

        juce::StringArray lines;
        lines.addLines (mapFile.loadFileAsString());
        std::vector<Region> regions;
        Region current;
        bool inRegion = false;

        auto finishRegion = [&]() -> bool
        {
            if (! inRegion)
                return true;

            const auto& zone = current.zone;
            if (zone.file == juce::File() || ! zone.file.existsAsFile()
                || zone.lowNote > zone.highNote || zone.lowVelocity > zone.highVelocity)
            {
                error = "Invalid or missing sample region.";
                return false;
            }

            regions.push_back (current);
            return true;
        };

        for (int lineIndex = 0; lineIndex < lines.size(); ++lineIndex)
        {
            const auto line = lines[lineIndex].upToFirstOccurrenceOf ("//", false, false).trim();
            if (line.isEmpty())
                continue;

            if (line == "<region>")
            {
                if (! finishRegion())
                    return false;
                current = Region {};
                inRegion = true;
                continue;
            }

            if (! inRegion || line.startsWithChar ('<') || line.startsWithChar ('#'))
            {
                error = "Only flat region maps are supported. Line " + juce::String (lineIndex + 1);
                return false;
            }

            const int separator = line.indexOfChar ('=');
            if (separator < 0)
            {
                error = "Invalid region field at line " + juce::String (lineIndex + 1);
                return false;
            }

            const auto key = line.substring (0, separator).trim();
            const auto value = line.substring (separator + 1).trim().unquoted();

            if (key == "sample")
            {
                const juce::String prefix ("../Samples/");
                if (! value.startsWith (prefix))
                {
                    error = "Sample path must be relative to the bank Samples folder.";
                    return false;
                }

                const auto relative = value.substring (prefix.length());
                if (relative.isEmpty() || relative.contains (".."))
                {
                    error = "Invalid sample path.";
                    return false;
                }

                current.zone.file = bankRoot.getChildFile ("Samples").getChildFile (relative);
            }
            else if (key == "lokey" || key == "hikey" || key == "pitch_keycenter"
                     || key == "lovel" || key == "hivel" || key == "key"
                     || key == "seq_position")
            {
                int number = 0;
                if (! parseMidiNumber (value, number))
                {
                    error = "Invalid numeric field at line " + juce::String (lineIndex + 1);
                    return false;
                }

                if (key == "lokey") current.zone.lowNote = number;
                else if (key == "hikey") current.zone.highNote = number;
                else if (key == "pitch_keycenter") current.zone.rootNote = number;
                else if (key == "lovel") current.zone.lowVelocity = std::max (1, number);
                else if (key == "hivel") current.zone.highVelocity = std::max (1, number);
                else if (key == "seq_position") current.sequence = std::max (1, number);
                else if (key == "key")
                    current.zone.lowNote = current.zone.highNote = current.zone.rootNote = number;
            }
        }

        if (! finishRegion())
            return false;
        if (regions.empty())
        {
            error = "No regions found.";
            return false;
        }

        // Sequence order determines the cycling order in the sample library.
        std::stable_sort (regions.begin(), regions.end(),
                          [] (const Region& a, const Region& b) { return a.sequence < b.sequence; });

        std::vector<SampleLibrary::Zone> zones;
        zones.reserve (regions.size());
        for (const auto& region : regions)
        {
            const auto& zone = region.zone;
            const auto duplicate = std::find_if (zones.begin(), zones.end(), [&zone] (const auto& other)
            {
                return other.file == zone.file && other.rootNote == zone.rootNote
                    && other.lowNote == zone.lowNote && other.highNote == zone.highNote
                    && other.lowVelocity == zone.lowVelocity && other.highVelocity == zone.highVelocity;
            });
            if (duplicate == zones.end())
                zones.push_back (zone);
        }

        destination = std::move (zones);
        error.clear();
        return true;
    }

private:
    struct Region
    {
        SampleLibrary::Zone zone;
        int sequence = 1;
    };

    static bool parseMidiNumber (const juce::String& text, int& number)
    {
        if (text.isEmpty() || text.length() > 3 || ! text.containsOnly ("0123456789"))
            return false;

        number = text.getIntValue();
        return number >= 0 && number <= 127;
    }
};
