#include "PluginProcessor.h"
#include <algorithm>

VelvetStringAudioProcessor::VelvetStringAudioProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void VelvetStringAudioProcessor::prepareToPlay (double sampleRate, int)
{
    for (auto& slot : voices)
        slot.voice.prepare (sampleRate);

    stopAllVoices (false, 0);
    sustainPedal.fill (false);
    voiceAge = 0;
}

void VelvetStringAudioProcessor::releaseResources()
{
    stopAllVoices (false, 0);
    sustainPedal.fill (false);
}

bool VelvetStringAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return layouts.getMainInputChannelSet().isDisabled()
        && (output == juce::AudioChannelSet::mono()
            || output == juce::AudioChannelSet::stereo());
}

void VelvetStringAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                               juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();
    int position = 0;

    for (const auto metadata : midiMessages)
    {
        const int eventPosition = std::clamp (metadata.samplePosition, position, numSamples);
        renderVoices (buffer, position, eventPosition - position);
        position = eventPosition;

        // Only construct short channel messages. Ignore system messages here.
        if (metadata.numBytes == 3 && metadata.data != nullptr)
        {
            const auto status = metadata.data[0] & 0xf0;
            if (status == 0x80 || status == 0x90 || status == 0xb0)
                handleMidiMessage (juce::MidiMessage (metadata.data, metadata.numBytes));
        }
    }

    renderVoices (buffer, position, numSamples - position);
    midiMessages.clear();
}

void VelvetStringAudioProcessor::handleMidiMessage (const juce::MidiMessage& message)
{
    const int channel = message.getChannel();
    if (channel < 1 || channel > 16)
        return;

    if (message.isNoteOn())
        startVoice (message.getNoteNumber(), channel, message.getFloatVelocity());
    else if (message.isNoteOff())
        stopVoice (message.getNoteNumber(), channel, true);
    else if (message.isController())
    {
        const int controller = message.getControllerNumber();
        if (controller == 64)
        {
            const auto index = static_cast<std::size_t> (channel - 1);
            const bool down = message.getControllerValue() >= 64;
            if (sustainPedal[index] && ! down)
                releaseSustainedNotes (channel);
            sustainPedal[index] = down;
        }
        else if (controller == 120 || controller == 123)
        {
            stopAllVoices (controller == 123, channel);
            sustainPedal[static_cast<std::size_t> (channel - 1)] = false;
        }
    }
}

void VelvetStringAudioProcessor::startVoice (int note, int channel, float velocity)
{
    auto* selected = &voices.front();
    for (auto& slot : voices)
    {
        if (! slot.voice.isActive())
        {
            selected = &slot;
            break;
        }
        if (slot.age < selected->age)
            selected = &slot;
    }

    selected->voice.noteOn (note, velocity);
    selected->note = note;
    selected->channel = channel;
    selected->keyDown = true;
    selected->age = ++voiceAge;
}

void VelvetStringAudioProcessor::stopVoice (int note, int channel, bool allowTailOff)
{
    for (auto& slot : voices)
    {
        if (slot.note != note || slot.channel != channel || ! slot.keyDown)
            continue;

        slot.keyDown = false;
        if (! allowTailOff)
            slot.voice.reset();
        else if (! sustainPedal[static_cast<std::size_t> (channel - 1)])
            slot.voice.noteOff();
    }
}

void VelvetStringAudioProcessor::releaseSustainedNotes (int channel)
{
    for (auto& slot : voices)
        if (slot.channel == channel && ! slot.keyDown)
            slot.voice.noteOff();
}

void VelvetStringAudioProcessor::stopAllVoices (bool allowTailOff, int channel)
{
    for (auto& slot : voices)
    {
        if (channel != 0 && slot.channel != channel)
            continue;

        if (allowTailOff)
            slot.voice.noteOff();
        else
            slot.voice.reset();

        slot.keyDown = false;
        slot.note = -1;
        slot.channel = 0;
    }
}

void VelvetStringAudioProcessor::renderVoices (juce::AudioBuffer<float>& buffer,
                                                int startSample, int numSamples)
{
    if (numSamples <= 0)
        return;

    constexpr float voiceGain = 0.2f;
    const int channels = buffer.getNumChannels();
    for (auto& slot : voices)
    {
        if (! slot.voice.isActive())
            continue;

        for (int i = 0; i < numSamples && slot.voice.isActive(); ++i)
        {
            const float sample = voiceGain * slot.voice.renderSample();
            for (int channel = 0; channel < channels; ++channel)
                buffer.addSample (channel, startSample + i, sample);
        }
    }
}

juce::AudioProcessorEditor* VelvetStringAudioProcessor::createEditor()
{
    return nullptr;
}

bool VelvetStringAudioProcessor::hasEditor() const
{
    return false;
}

const juce::String VelvetStringAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool VelvetStringAudioProcessor::acceptsMidi() const { return true; }
bool VelvetStringAudioProcessor::producesMidi() const { return false; }
bool VelvetStringAudioProcessor::isMidiEffect() const { return false; }
double VelvetStringAudioProcessor::getTailLengthSeconds() const { return 140.0; }

int VelvetStringAudioProcessor::getNumPrograms() { return 1; }
int VelvetStringAudioProcessor::getCurrentProgram() { return 0; }
void VelvetStringAudioProcessor::setCurrentProgram (int) {}

const juce::String VelvetStringAudioProcessor::getProgramName (int)
{
    return {};
}

void VelvetStringAudioProcessor::changeProgramName (int, const juce::String&)
{
}

void VelvetStringAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    destData.reset();
}

void VelvetStringAudioProcessor::setStateInformation (const void*, int)
{
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetStringAudioProcessor();
}
