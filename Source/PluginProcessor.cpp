#include "PluginProcessor.h"

VelvetStringAudioProcessor::VelvetStringAudioProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void VelvetStringAudioProcessor::prepareToPlay (double, int)
{
}

void VelvetStringAudioProcessor::releaseResources()
{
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
    midiMessages.clear();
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
double VelvetStringAudioProcessor::getTailLengthSeconds() const { return 0.0; }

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
