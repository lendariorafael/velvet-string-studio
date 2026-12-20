#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <atomic>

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

    outputGain.reset (sampleRate > 0.0 ? sampleRate : 44100.0, 0.02);
    const auto* level = parameters.getRawParameterValue (InstrumentParameters::outputLevel);
    const float gain = juce::Decibels::decibelsToGain (level != nullptr ? level->load (std::memory_order_relaxed) : 0.0f);
    outputGain.setCurrentAndTargetValue (gain);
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
    if (const auto* value = parameters.getRawParameterValue (InstrumentParameters::brightness))
    {
        const float brightness = value->load (std::memory_order_relaxed);
        for (auto& slot : voices)
            slot.voice.setBrightness (brightness);
    }

    if (const auto* value = parameters.getRawParameterValue (InstrumentParameters::damping))
    {
        const float damping = value->load (std::memory_order_relaxed);
        for (auto& slot : voices)
            slot.voice.setDamping (damping);
    }

    if (const auto* value = parameters.getRawParameterValue (InstrumentParameters::outputLevel))
        outputGain.setTargetValue (juce::Decibels::decibelsToGain (value->load (std::memory_order_relaxed)));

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

    const int channels = buffer.getNumChannels();
    for (int sample = 0; sample < numSamples; ++sample)
    {
        const float gain = outputGain.getNextValue();
        for (int channel = 0; channel < channels; ++channel)
            buffer.getWritePointer (channel)[sample] *= gain;
    }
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
    return new VelvetStringEditor (*this);
}

bool VelvetStringAudioProcessor::hasEditor() const
{
    return true;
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
    const auto state = parameters.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VelvetStringAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetStringAudioProcessor();
}
