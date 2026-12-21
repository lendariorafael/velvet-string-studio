#pragma once

#include "PluginProcessor.h"
#include <array>
#include <memory>

class StudioRotaryLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float position, float startAngle, float endAngle, juce::Slider&) override;
};

class InstrumentView final : public juce::Component
{
public:
    enum class Type { Electric, SemiHollow, Nylon, Steel };
    void setType (Type type);
    void setSignalLevel (float level);
    void paint (juce::Graphics& graphics) override;

private:
    Type instrumentType = Type::Electric;
    float signalLevel = 0.0f;
};

class SignalDisplay final : public juce::Component
{
public:
    static constexpr std::size_t frameSize = VelvetStringAudioProcessor::signalFrameSize;
    using Frame = std::array<float, frameSize>;
    void setFrame (const Frame& frame);
    void paint (juce::Graphics& graphics) override;

private:
    Frame samples {};
};

class VelvetStringEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetStringEditor (VelvetStringAudioProcessor& processor);
    ~VelvetStringEditor() override;
    void paint (juce::Graphics& graphics) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    void timerCallback() override;
    void configureKnob (juce::Slider&, juce::Label&, const juce::String&);
    void showArticulations (bool show);

    VelvetStringAudioProcessor& processor;
    StudioRotaryLookAndFeel rotaryStyle;
    InstrumentView instrumentView;
    SignalDisplay signalDisplay;
    juce::ComboBox presetSelector, instrumentSelector, rhythmSelector, divisionSelector;
    juce::TextButton previousPreset { "<" }, nextPreset { ">" }, articulationButton { "Articulacoes" };
    juce::Slider brightnessKnob, dampingKnob, outputKnob;
    juce::Label brightnessLabel, dampingLabel, outputLabel;
    juce::Component articulationPanel;
    std::array<juce::Slider, 4> effectKnobs;
    std::array<juce::Label, 4> effectLabels;
    std::array<juce::Slider, 7> articulationKnobs;
    std::array<juce::Label, 7> articulationLabels;
    std::unique_ptr<SliderAttachment> brightnessAttachment, dampingAttachment, outputAttachment;
    std::array<std::unique_ptr<SliderAttachment>, 4> effectAttachments;
    std::array<std::unique_ptr<SliderAttachment>, 7> articulationAttachments;
    std::unique_ptr<ComboAttachment> instrumentAttachment, rhythmAttachment, divisionAttachment;
    juce::String bankStatus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetStringEditor)
};
