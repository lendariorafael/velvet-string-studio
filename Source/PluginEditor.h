#pragma once

#include "PluginProcessor.h"
#include <array>
#include <memory>

class StudioRotaryLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& graphics, int x, int y, int width, int height,
                           float position, float startAngle, float endAngle,
                           juce::Slider& slider) override;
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
    static constexpr std::size_t frameSize = 128;
    using Frame = std::array<float, frameSize>;

    // Update the display from the UI thread.
    void setFrame (const Frame& frame);
    void paint (juce::Graphics& graphics) override;

private:
    Frame samples {};
};

class VelvetStringEditor final : public juce::AudioProcessorEditor,
                                 private juce::Timer
{
public:
    explicit VelvetStringEditor (VelvetStringAudioProcessor& processor);
    ~VelvetStringEditor() override;

    void paint (juce::Graphics& graphics) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;
    void configureKnob (juce::Slider& slider, juce::Label& label, const juce::String& text);
    void showArticulations (bool show);

    VelvetStringAudioProcessor& processor;
    StudioRotaryLookAndFeel rotaryStyle;
    InstrumentView instrumentView;
    SignalDisplay signalDisplay;

    juce::ComboBox presetSelector;
    juce::TextButton previousPreset { "<" };
    juce::TextButton nextPreset { ">" };
    juce::TextButton articulationButton { "Articulacoes" };

    juce::Slider brightnessKnob;
    juce::Slider dampingKnob;
    juce::Slider outputKnob;
    juce::Label brightnessLabel;
    juce::Label dampingLabel;
    juce::Label outputLabel;
    juce::Component articulationPanel;

    std::unique_ptr<SliderAttachment> brightnessAttachment;
    std::unique_ptr<SliderAttachment> dampingAttachment;
    std::unique_ptr<SliderAttachment> outputAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetStringEditor)
};
