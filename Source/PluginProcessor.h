#pragma once

#include <JuceHeader.h>

#include "PluckedStringVoice.h"
#include "SampledGuitarVoice.h"
#include "InstrumentParameters.h"
#include <array>
#include <cstdint>

class VelvetStringAudioProcessor final : public juce::AudioProcessor
{
public:
    VelvetStringAudioProcessor();
    ~VelvetStringAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer,
                       juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getParameterState() noexcept { return parameters; }

private:
    static constexpr std::size_t maxVoices = 12;

    struct VoiceSlot
    {
        PluckedStringVoice voice;
        SampledGuitarVoice sampledVoice;
        int note = -1;
        int channel = 0;
        std::uint64_t age = 0;
        bool keyDown = false;
    };

    void handleMidiMessage (const juce::MidiMessage& message);
    void startVoice (int note, int channel, float velocity);
    void stopVoice (int note, int channel, bool allowTailOff);
    void releaseSustainedNotes (int channel);
    void renderVoices (juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    void stopAllVoices (bool allowTailOff, int channel);

    // Keep the bank alive for the entire lifetime of its playback voices.
    SampleLibrary sampleLibrary;
    bool sampleBankReady = false;
    std::uint32_t sampleVariation = 0;
    std::array<VoiceSlot, maxVoices> voices;
    std::array<bool, 16> sustainPedal {};
    std::uint64_t voiceAge = 0;

    juce::AudioProcessorValueTreeState parameters {
        *this, nullptr, "InstrumentState", InstrumentParameters::createLayout()
    };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGain { 1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetStringAudioProcessor)
};
