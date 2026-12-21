#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

VelvetStringAudioProcessor::VelvetStringAudioProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    brightnessParam = parameters.getRawParameterValue (InstrumentParameters::brightness);
    dampingParam = parameters.getRawParameterValue (InstrumentParameters::damping);
    levelParam = parameters.getRawParameterValue (InstrumentParameters::outputLevel);
    instrumentParam = parameters.getRawParameterValue (InstrumentParameters::instrument);
    chorusParam = parameters.getRawParameterValue (InstrumentParameters::chorus);
    delayParam = parameters.getRawParameterValue (InstrumentParameters::delay);
    reverbParam = parameters.getRawParameterValue (InstrumentParameters::reverb);
    mixParam = parameters.getRawParameterValue (InstrumentParameters::effectMix);
    muteParam = parameters.getRawParameterValue (InstrumentParameters::palmMute);
    vibratoParam = parameters.getRawParameterValue (InstrumentParameters::vibrato);
    vibratoRateParam = parameters.getRawParameterValue (InstrumentParameters::vibratoRate);
    humanizeParam = parameters.getRawParameterValue (InstrumentParameters::humanize);
    slideParam = parameters.getRawParameterValue (InstrumentParameters::slide);
    legatoParam = parameters.getRawParameterValue (InstrumentParameters::legato);
    noiseParam = parameters.getRawParameterValue (InstrumentParameters::fretNoise);
    rhythmModeParam = parameters.getRawParameterValue (InstrumentParameters::rhythmMode);
    rhythmDivisionParam = parameters.getRawParameterValue (InstrumentParameters::rhythmDivision);
    for (auto& sample : signalFrames) sample.store (0.0f, std::memory_order_relaxed);
}

void VelvetStringAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    for (auto& slot : voices)
    {
        slot.voice.prepare (sampleRate);
        slot.sampledVoice.prepare (sampleRate);
    }
    stopAllVoices (false, 0);
    sustainPedal.fill (false);
    voiceAge = 0;
    sampleVariation = 0;
    sampleClock = 0;
    timingRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    currentRhythmMode = 0;
    rhythm.prepare (timingRate);
    pitchBend.fill (0.0f);
    for (auto& channel : rhythmDeferred) channel.fill (false);
    sampleBank->start();

    effects.prepare (sampleRate, samplesPerBlock);
    const double rate = sampleRate > 0.0 ? sampleRate : 44100.0;
    outputGain.reset (rate, 0.02);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (
        levelParam != nullptr ? levelParam->load (std::memory_order_relaxed) : 0.0f));
    signalStride = std::max (1, static_cast<int> (rate / 4000.0));
    signalCountdown = 0;
}

void VelvetStringAudioProcessor::releaseResources()
{
    stopAllVoices (false, 0);
    sustainPedal.fill (false);
    effects.reset();
    rhythm.reset();
}

bool VelvetStringAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return layouts.getMainInputChannelSet().isDisabled()
        && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
}

void VelvetStringAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                               juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const auto read = [] (const std::atomic<float>* value, float fallback) noexcept
    {
        return value != nullptr ? value->load (std::memory_order_relaxed) : fallback;
    };

    const float brightness = read (brightnessParam, 0.65f);
    const float damping = read (dampingParam, 0.35f);
    for (auto& slot : voices)
    {
        slot.voice.setBrightness (brightness);
        slot.voice.setDamping (damping);
        if (slot.usingSample && slot.isActive()) updateExpression (slot);
    }
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (read (levelParam, 0.0f)));

    double bpm = 120.0;
    if (auto* playHead = getPlayHead())
        if (auto info = playHead->getPosition())
            if (auto tempo = info->getBpm())
                bpm = *tempo;
    const int mode = std::clamp (juce::roundToInt (read (rhythmModeParam, 0.0f)), 0, 3);
    if (mode != currentRhythmMode)
    {
        stopAllVoices (false, 0);
        rhythm.reset();
        for (auto& channel : rhythmDeferred) channel.fill (false);
        currentRhythmMode = mode;
    }
    rhythm.setTempo (bpm, juce::roundToInt (read (rhythmDivisionParam, 1.0f)));

    buffer.clear();
    const int numSamples = buffer.getNumSamples();
    int position = 0;
    for (const auto metadata : midiMessages)
    {
        const int eventPosition = std::clamp (metadata.samplePosition, position, numSamples);
        renderVoices (buffer, position, eventPosition - position);
        position = eventPosition;
        if (metadata.numBytes == 3 && metadata.data != nullptr)
        {
            const auto status = metadata.data[0] & 0xf0;
            if (status == 0x80 || status == 0x90 || status == 0xb0 || status == 0xe0)
                handleMidiMessage (juce::MidiMessage (metadata.data, metadata.numBytes));
        }
    }
    renderVoices (buffer, position, numSamples - position);
    midiMessages.clear();



    effects.process (buffer, bpm, brightness, read (chorusParam, 0.22f),
                     read (delayParam, 0.18f), read (reverbParam, 0.28f), read (mixParam, 0.75f));

    const int channels = buffer.getNumChannels();
    for (int sample = 0; sample < numSamples; ++sample)
    {
        const float gain = outputGain.getNextValue();
        for (int channel = 0; channel < channels; ++channel)
        {
            auto* data = buffer.getWritePointer (channel);
            const float value = data[sample] * gain;
            const float magnitude = std::abs (value);
            data[sample] = magnitude > 0.95f
                ? std::copysign (0.95f + 0.05f * std::tanh ((magnitude - 0.95f) * 20.0f), value)
                : value;
        }
    }
    publishSignal (buffer);
}

void VelvetStringAudioProcessor::handleMidiMessage (const juce::MidiMessage& message)
{
    const int channel = message.getChannel();
    if (channel < 1 || channel > 16) return;
    if (message.isNoteOn())
    {
        if (currentRhythmMode != 0)
        {
            rhythmDeferred[static_cast<std::size_t> (channel - 1)][static_cast<std::size_t> (message.getNoteNumber())] = false;
            rhythm.hold (message.getNoteNumber(), channel, message.getFloatVelocity());
        }
        else startVoice (message.getNoteNumber(), channel, message.getFloatVelocity());
    }
    else if (message.isNoteOff())
    {
        if (currentRhythmMode != 0)
        {
            const auto channelIndex = static_cast<std::size_t> (channel - 1);
            if (sustainPedal[channelIndex])
                rhythmDeferred[channelIndex][static_cast<std::size_t> (message.getNoteNumber())] = true;
            else rhythm.release (message.getNoteNumber(), channel);
        }
        else stopVoice (message.getNoteNumber(), channel, true);
    }
    else if (message.isPitchWheel())
    {
        const float bend = 2.0f * (static_cast<float> (message.getPitchWheelValue()) - 8192.0f) / 8192.0f;
        pitchBend[static_cast<std::size_t> (channel - 1)] = bend;
        for (auto& slot : voices)
            if (slot.channel == channel && slot.usingSample && slot.isActive()) updateExpression (slot);
    }
    else if (message.isController())
    {
        const int controller = message.getControllerNumber();
        const auto index = static_cast<std::size_t> (channel - 1);
        if (controller == 64)
        {
            const bool down = message.getControllerValue() >= 64;
            if (sustainPedal[index] && ! down)
            {
                releaseSustainedNotes (channel);
                for (int note = 0; note < 128; ++note)
                {
                    if (rhythmDeferred[index][static_cast<std::size_t> (note)])
                        rhythm.release (note, channel);
                }
                rhythmDeferred[index].fill (false);
            }
            sustainPedal[index] = down;
        }
        else if (controller == 120 || controller == 123)
        {
            rhythm.clearChannel (channel);
            rhythmDeferred[index].fill (false);
            stopAllVoices (controller == 123, channel);
            sustainPedal[index] = false;
        }
    }
}

void VelvetStringAudioProcessor::startVoice (int note, int channel, float velocity)
{
    const SampleLibrary::Sample* sample = nullptr;
    const bool useSamples = sampleBank->isReady();
    if (useSamples)
    {
        const int instrument = instrumentParam != nullptr
            ? std::clamp (juce::roundToInt (instrumentParam->load (std::memory_order_relaxed)), 0, 3) : 0;
        const auto& library = sampleBank->getLibrary (instrument);
        const int midiVelocity = std::clamp (juce::roundToInt (velocity * 127.0f), 1, 127);
        sample = library.select (note, midiVelocity, sampleVariation++);
        if (sample == nullptr) return;
    }

    const float slide = slideParam != nullptr ? slideParam->load (std::memory_order_relaxed) : 0.0f;
    const float legato = legatoParam != nullptr ? legatoParam->load (std::memory_order_relaxed) : 0.0f;
    const float noise = noiseParam != nullptr ? noiseParam->load (std::memory_order_relaxed) : 0.0f;
    VoiceSlot* previous = nullptr;
    if (useSamples && currentRhythmMode == 0)
    {
        for (auto& slot : voices)
        {
            const auto age = sampleClock - slot.startedAt;
            if (slot.keyDown && slot.channel == channel && slot.isActive()
                && age >= static_cast<std::uint64_t> (timingRate * 0.02)
                && age <= static_cast<std::uint64_t> (timingRate * 0.5)
                && std::abs (slot.note - note) <= 12
                && (previous == nullptr || slot.startedAt > previous->startedAt))
                previous = &slot;
        }
    }
    const int previousNote = previous != nullptr ? previous->note : note;

    auto* selected = &voices.front();
    for (auto& slot : voices)
    {
        if (! slot.isActive()) { selected = &slot; break; }
        if (slot.age < selected->age) selected = &slot;
    }

    selected->reset();
    selected->usingSample = useSamples;
    selected->channel = channel;
    const float human = humanizeParam != nullptr ? humanizeParam->load (std::memory_order_relaxed) : 0.0f;
    auto randomBipolar = [this]() noexcept
    {
        humanState ^= humanState << 13;
        humanState ^= humanState >> 17;
        humanState ^= humanState << 5;
        return static_cast<float> (humanState >> 8) * (2.0f / 16777215.0f) - 1.0f;
    };
    selected->detune = randomBipolar() * 0.045f * human;
    velocity = std::clamp (velocity * (1.0f + randomBipolar() * 0.08f * human), 0.0f, 1.0f);
    if (useSamples)
    {
        const float damping = dampingParam != nullptr ? dampingParam->load (std::memory_order_relaxed) : 0.35f;
        const float mute = muteParam != nullptr ? muteParam->load (std::memory_order_relaxed) : 0.0f;
        selected->sampledVoice.setReleaseSeconds (0.035f + 0.8f * (1.0f - damping));
        updateExpression (*selected);
        if (! selected->sampledVoice.noteOn (sample, note, velocity, mute)) return;
        if (previous != nullptr)
        {
            if (slide > 0.0f || legato > 0.0f)
            {
                if (previous != selected) { previous->keyDown = false; previous->noteOff(); }
                selected->sampledVoice.setTransition (slide > 0.0f ? static_cast<float> (previousNote - note) : 0.0f,
                                                       0.01f + 0.16f * slide, legato, noise);
            }
            else
                selected->sampledVoice.setTransition (0.0f, 0.01f, 0.0f, noise);
        }
    }
    else
        selected->voice.noteOn (note, velocity);

    selected->note = note;
    selected->channel = channel;
    selected->keyDown = true;
    selected->age = ++voiceAge;
    selected->startedAt = sampleClock;
}

void VelvetStringAudioProcessor::updateExpression (VoiceSlot& slot) noexcept
{
    const float depth = vibratoParam != nullptr ? vibratoParam->load (std::memory_order_relaxed) : 0.0f;
    const float rate = vibratoRateParam != nullptr ? vibratoRateParam->load (std::memory_order_relaxed) : 0.35f;
    const auto channel = static_cast<std::size_t> (std::clamp (slot.channel, 1, 16) - 1);
    slot.sampledVoice.setExpression (pitchBend[channel] + slot.detune, depth, 3.0f + 5.0f * rate);
}

void VelvetStringAudioProcessor::stopVoice (int note, int channel, bool allowTailOff)
{
    for (auto& slot : voices)
    {
        if (slot.note != note || slot.channel != channel || ! slot.keyDown) continue;
        slot.keyDown = false;
        if (! allowTailOff) slot.reset();
        else if (! sustainPedal[static_cast<std::size_t> (channel - 1)]) slot.noteOff();
    }
}

void VelvetStringAudioProcessor::releaseSustainedNotes (int channel)
{
    for (auto& slot : voices)
        if (slot.channel == channel && ! slot.keyDown) slot.noteOff();
}

void VelvetStringAudioProcessor::stopAllVoices (bool allowTailOff, int channel)
{
    for (auto& slot : voices)
    {
        if (channel != 0 && slot.channel != channel) continue;
        if (allowTailOff) slot.noteOff(); else slot.reset();
        slot.keyDown = false;
        slot.note = -1;
        slot.channel = 0;
    }
}

void VelvetStringAudioProcessor::renderVoices (juce::AudioBuffer<float>& buffer, int start, int count)
{
    if (currentRhythmMode == 0)
    {
        renderDirectVoices (buffer, start, count);
        return;
    }

    rhythm.render (start, count, currentRhythmMode,
        [this, &buffer] (int offset, int length) { renderDirectVoices (buffer, offset, length); },
        [this] (int note, int channel, float velocity) { startVoice (note, channel, velocity); },
        [this] (int note, int channel) { stopVoice (note, channel, true); });
}

void VelvetStringAudioProcessor::renderDirectVoices (juce::AudioBuffer<float>& buffer, int start, int count)
{
    if (count <= 0 || buffer.getNumChannels() < 1) return;
    sampleClock += static_cast<std::uint64_t> (count);
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    for (auto& slot : voices)
    {
        for (int i = 0; i < count && slot.isActive(); ++i)
        {
            float l = 0.0f, r = 0.0f;
            if (slot.usingSample)
            {
                slot.sampledVoice.renderFrame (l, r);
                l *= 0.55f;
                r *= 0.55f;
            }
            else
                l = r = 0.2f * slot.voice.renderSample();

            if (right != nullptr)
            {
                left[start + i] += l;
                right[start + i] += r;
            }
            else left[start + i] += 0.5f * (l + r);
        }
    }
}

void VelvetStringAudioProcessor::publishSignal (const juce::AudioBuffer<float>& buffer) noexcept
{
    if (buffer.getNumChannels() < 1) return;
    const auto* data = buffer.getReadPointer (0);
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        if (--signalCountdown > 0) continue;
        signalFrames[signalWriteIndex].store (data[i], std::memory_order_relaxed);
        signalWriteIndex = (signalWriteIndex + 1) % signalFrameSize;
        signalCountdown = signalStride;
    }
    publishedSignalIndex.store (signalWriteIndex, std::memory_order_release);
}

void VelvetStringAudioProcessor::getSignalFrame (std::array<float, signalFrameSize>& frame) const noexcept
{
    const auto start = publishedSignalIndex.load (std::memory_order_acquire);
    for (std::size_t i = 0; i < signalFrameSize; ++i)
        frame[i] = signalFrames[(start + i) % signalFrameSize].load (std::memory_order_relaxed);
}

bool VelvetStringAudioProcessor::hasInstrumentBank (int index) const noexcept
{
    return sampleBank->hasInstrument (index);
}

juce::String VelvetStringAudioProcessor::getSampleBankStatusText() const
{
    switch (sampleBank->getStatus())
    {
        case SampleBankService::Status::ready: return "BANCO REAL ATIVO";
        case SampleBankService::Status::partial: return "BANCOS PARCIAIS - VERIFIQUE O PACOTE";
        case SampleBankService::Status::loading: return "CARREGANDO BANCO";
        case SampleBankService::Status::missing: return "BANCO AUSENTE - INSTALE O PACOTE";
        case SampleBankService::Status::failed: return "ERRO NO BANCO";
        default: return "BANCO EM ESPERA";
    }
}

juce::AudioProcessorEditor* VelvetStringAudioProcessor::createEditor() { return new VelvetStringEditor (*this); }
bool VelvetStringAudioProcessor::hasEditor() const { return true; }
const juce::String VelvetStringAudioProcessor::getName() const { return JucePlugin_Name; }
bool VelvetStringAudioProcessor::acceptsMidi() const { return true; }
bool VelvetStringAudioProcessor::producesMidi() const { return false; }
bool VelvetStringAudioProcessor::isMidiEffect() const { return false; }
double VelvetStringAudioProcessor::getTailLengthSeconds() const { return 140.0; }
int VelvetStringAudioProcessor::getNumPrograms() { return 1; }
int VelvetStringAudioProcessor::getCurrentProgram() { return 0; }
void VelvetStringAudioProcessor::setCurrentProgram (int) {}
const juce::String VelvetStringAudioProcessor::getProgramName (int) { return {}; }
void VelvetStringAudioProcessor::changeProgramName (int, const juce::String&) {}

void VelvetStringAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml()) copyXmlToBinary (*xml, destData);
}

void VelvetStringAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetStringAudioProcessor(); }
