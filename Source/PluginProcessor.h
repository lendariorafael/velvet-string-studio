#pragma once

#include <JuceHeader.h>
#include "PluckedStringVoice.h"
#include "SampledGuitarVoice.h"
#include "SampleBankService.h"
#include "StudioEffects.h"
#include "RhythmEngine.h"
#include "InstrumentParameters.h"
#include <array>
#include <atomic>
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
    static constexpr std::size_t signalFrameSize = 128;
    void getSignalFrame (std::array<float, signalFrameSize>& frame) const noexcept;
    juce::String getSampleBankStatusText() const;
    bool hasInstrumentBank (int index) const noexcept;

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
        bool usingSample = false;
        float detune = 0.0f;
        std::uint64_t startedAt = 0;
        bool isActive() const noexcept { return usingSample ? sampledVoice.isActive() : voice.isActive(); }
        void reset() noexcept { voice.reset(); sampledVoice.reset(); }
        void noteOff() noexcept { if (usingSample) sampledVoice.noteOff(); else voice.noteOff(); }
    };

    void handleMidiMessage (const juce::MidiMessage& message);
    void startVoice (int note, int channel, float velocity);
    void stopVoice (int note, int channel, bool allowTailOff);
    void releaseSustainedNotes (int channel);
    void renderVoices (juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    void stopAllVoices (bool allowTailOff, int channel);
    void renderDirectVoices (juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    void publishSignal (const juce::AudioBuffer<float>& buffer) noexcept;
    void updateExpression (VoiceSlot& slot) noexcept;

    juce::SharedResourcePointer<SampleBankService> sampleBank;
    std::array<VoiceSlot, maxVoices> voices;
    std::array<bool, 16> sustainPedal {};
    std::array<std::array<bool, 128>, 16> rhythmDeferred {};
    std::uint64_t voiceAge = 0;
    std::uint32_t sampleVariation = 0;
    std::uint32_t humanState = 0x3a91f26du;
    std::array<float, 16> pitchBend {};
    StudioEffects effects;
    RhythmEngine rhythm;
    int currentRhythmMode = 0;
    double timingRate = 44100.0;
    std::uint64_t sampleClock = 0;

    juce::AudioProcessorValueTreeState parameters {
        *this, nullptr, "InstrumentState", InstrumentParameters::createLayout()
    };
    std::atomic<float>* brightnessParam = nullptr;
    std::atomic<float>* dampingParam = nullptr;
    std::atomic<float>* levelParam = nullptr;
    std::atomic<float>* instrumentParam = nullptr;
    std::atomic<float>* chorusParam = nullptr;
    std::atomic<float>* delayParam = nullptr;
    std::atomic<float>* reverbParam = nullptr;
    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* muteParam = nullptr;
    std::atomic<float>* vibratoParam = nullptr;
    std::atomic<float>* vibratoRateParam = nullptr;
    std::atomic<float>* humanizeParam = nullptr;
    std::atomic<float>* slideParam = nullptr;
    std::atomic<float>* legatoParam = nullptr;
    std::atomic<float>* noiseParam = nullptr;
    std::atomic<float>* rhythmModeParam = nullptr;
    std::atomic<float>* rhythmDivisionParam = nullptr;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGain { 1.0f };

    std::array<std::atomic<float>, signalFrameSize> signalFrames;
    std::atomic<std::size_t> publishedSignalIndex { 0 };
    std::size_t signalWriteIndex = 0;
    int signalCountdown = 0, signalStride = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetStringAudioProcessor)
};
