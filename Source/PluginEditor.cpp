#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace
{
const juce::Colour background { 0xff0b0d12 };
const juce::Colour panel { 0xff141821 };
const juce::Colour border { 0xff29313e };
const juce::Colour accent { 0xff58dddf };
const juce::Colour muted { 0xff91a0b1 };
const juce::Colour textColour { 0xffe3eaf0 };
constexpr float pi = 3.14159265358979323846f;

void drawPanel (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (area.translated (0.0f, 3.0f), 12.0f);
    juce::ColourGradient gradient (juce::Colour (0xff1b202b), area.getTopLeft(),
                                   panel, area.getBottomLeft(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (area, 12.0f);
    g.setColour (border);
    g.drawRoundedRectangle (area.reduced (0.5f), 12.0f, 1.0f);
}

void drawCaption (juce::Graphics& g, const juce::String& text,
                  juce::Rectangle<int> area, float size, juce::Colour colour)
{
    g.setColour (colour);
    g.setFont (juce::Font (juce::FontOptions (size, juce::Font::bold)));
    g.drawText (text, area, juce::Justification::centredLeft, false);
}

juce::Point<float> dialPoint (float cx, float cy, float radius, float angle)
{
    return { cx + radius * std::sin (angle), cy - radius * std::cos (angle) };
}

struct StarterPreset
{
    const char* name;
    float brightness, damping, level, instrument;
    float chorus, delay, reverb, mix, mute, vibrato, rate, humanize;
};

constexpr StarterPreset presets[] {
    { "Velvet Current", 0.38f, 0.30f, 0.0f, 1.0f, 0.42f, 0.10f, 0.42f, 0.75f, 0.0f, 0.18f, 0.30f, 0.18f },
    { "Copper Tide", 0.78f, 0.48f, -1.0f, 0.0f, 0.12f, 0.28f, 0.17f, 0.65f, 0.25f, 0.04f, 0.45f, 0.20f },
    { "Cedar Glow", 0.52f, 0.24f, -2.0f, 2.0f, 0.22f, 0.18f, 0.32f, 0.75f, 0.05f, 0.10f, 0.35f, 0.25f }
};

void applyParameter (juce::AudioProcessorValueTreeState& state, const char* id, float value)
{
    if (auto* parameter = state.getParameter (id))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        parameter->endChangeGesture();
    }
}
}

void StudioRotaryLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y,
                                                 int width, int height, float position,
                                                 float startAngle, float endAngle,
                                                 juce::Slider&)
{
    const float diameter = static_cast<float> (std::min (width, height)) - 8.0f;
    if (diameter < 12.0f)
        return;

    const float cx = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
    const float cy = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
    const float radius = diameter * 0.5f;
    const float angle = startAngle + std::clamp (position, 0.0f, 1.0f) * (endAngle - startAngle);

    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.fillEllipse (cx - radius, cy - radius + 3.0f, diameter, diameter);

    juce::Path track;
    track.addCentredArc (cx, cy, radius - 2.0f, radius - 2.0f, 0.0f,
                         startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff333d49));
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    if (angle > startAngle)
    {
        juce::Path lit;
        lit.addCentredArc (cx, cy, radius - 2.0f, radius - 2.0f, 0.0f,
                           startAngle, angle, true);
        g.setColour (accent.withAlpha (0.20f));
        g.strokePath (lit, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (lit, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
    }

    const float body = radius * 0.79f;
    for (int i = 0; i < 96; ++i)
    {
        const float a = 2.0f * pi * static_cast<float> (i) / 96.0f;
        const float b = 2.0f * pi * static_cast<float> (i + 1) / 96.0f;
        const auto p = dialPoint (cx, cy, body, a);
        const auto q = dialPoint (cx, cy, body, b);
        const auto shade = static_cast<juce::uint8> (75.0f + 30.0f * std::cos (a - 0.7f)
                                                    + 12.0f * std::cos (3.0f * a));
        juce::Path wedge;
        wedge.startNewSubPath (cx, cy);
        wedge.lineTo (p);
        wedge.lineTo (q);
        wedge.closeSubPath();
        g.setColour (juce::Colour::fromRGB (shade, shade, static_cast<juce::uint8> (shade + 5)));
        g.fillPath (wedge);
    }

    const float inner = body * 0.88f;
    juce::ColourGradient metal (juce::Colour (0xff69717a), cx - inner, cy - inner,
                                juce::Colour (0xff20252c), cx + inner, cy + inner, false);
    metal.addColour (0.45, juce::Colour (0xff414851));
    metal.addColour (0.63, juce::Colour (0xff30363e));
    g.setGradientFill (metal);
    g.fillEllipse (cx - inner, cy - inner, 2.0f * inner, 2.0f * inner);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawEllipse (cx - inner, cy - inner, 2.0f * inner, 2.0f * inner, 1.0f);

    const auto tip = dialPoint (cx, cy, inner * 0.87f, angle);
    const auto base = dialPoint (cx, cy, inner * 0.40f, angle);
    g.setColour (accent);
    g.drawLine (base.x, base.y, tip.x, tip.y, 2.6f);
}

void InstrumentView::setType (Type type)
{
    if (instrumentType != type)
    {
        instrumentType = type;
        repaint();
    }
}

void InstrumentView::setSignalLevel (float level)
{
    const float next = std::isfinite (level) ? std::clamp (level, 0.0f, 1.0f) : 0.0f;
    if (signalLevel != next)
    {
        signalLevel = next;
        repaint();
    }
}

void InstrumentView::paint (juce::Graphics& g)
{
    if (getWidth() <= 0 || getHeight() <= 0)
        return;

    g.saveState();
    g.addTransform (juce::AffineTransform::scale (getWidth() / 760.0f, getHeight() / 230.0f));
    const bool acoustic = instrumentType == Type::Nylon || instrumentType == Type::Steel;

    juce::Path body;
    if (acoustic)
    {
        body.startNewSubPath (32.0f, 115.0f);
        body.cubicTo (24, 65, 57, 28, 102, 32);
        body.cubicTo (139, 32, 148, 63, 167, 67);
        body.cubicTo (188, 70, 203, 43, 235, 53);
        body.cubicTo (267, 62, 281, 90, 277, 115);
        body.cubicTo (281, 143, 263, 170, 233, 177);
        body.cubicTo (202, 184, 189, 159, 166, 163);
        body.cubicTo (144, 167, 137, 198, 99, 198);
        body.cubicTo (55, 198, 25, 161, 32, 115);
    }
    else
    {
        body.startNewSubPath (35, 117);
        body.cubicTo (27, 77, 48, 37, 91, 36);
        body.cubicTo (127, 33, 139, 60, 164, 69);
        body.cubicTo (195, 79, 212, 33, 254, 42);
        body.cubicTo (242, 57, 238, 77, 261, 88);
        body.cubicTo (278, 94, 286, 100, 286, 115);
        body.cubicTo (286, 132, 271, 139, 258, 144);
        body.cubicTo (240, 155, 243, 171, 253, 185);
        body.cubicTo (211, 196, 192, 156, 162, 165);
        body.cubicTo (136, 174, 123, 200, 87, 195);
        body.cubicTo (48, 190, 27, 157, 35, 117);
    }
    body.closeSubPath();

    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.fillPath (body, juce::AffineTransform::translation (2.0f, 7.0f));
    g.setColour (juce::Colour (0xff573321));
    g.fillPath (body, juce::AffineTransform::translation (0.0f, 3.0f));

    juce::ColourGradient wood (juce::Colour (0xffe9b16e), 60, 35,
                               juce::Colour (0xff713a23), 252, 195, false);
    wood.addColour (0.32, juce::Colour (0xffc67c40));
    wood.addColour (0.61, juce::Colour (0xffa2552d));
    g.setGradientFill (wood);
    g.fillPath (body);

    g.saveState();
    g.reduceClipRegion (body);
    for (int line = 0; line < 75; ++line)
    {
        juce::Path grain;
        const float base = 24.0f + static_cast<float> (line) * 2.5f;
        for (int step = 0; step <= 44; ++step)
        {
            const float px = 20.0f + static_cast<float> (step) * 6.5f;
            const float py = base + 2.2f * std::sin (px * 0.026f + line * 0.31f)
                                 + 0.8f * std::sin (px * 0.071f + line);
            if (step == 0) grain.startNewSubPath (px, py);
            else grain.lineTo (px, py);
        }
        g.setColour ((line % 3 == 0 ? juce::Colours::wheat : juce::Colours::black).withAlpha (0.11f));
        g.strokePath (grain, juce::PathStrokeType (0.55f));
    }
    g.restoreState();
    g.setColour (juce::Colour (0xfff4c98c).withAlpha (0.65f));
    g.strokePath (body, juce::PathStrokeType (1.3f));

    if (acoustic)
    {
        g.setColour (juce::Colour (0xffd6a266));
        g.fillEllipse (184, 87, 55, 55);
        g.setColour (juce::Colour (0xff24150e));
        g.fillEllipse (188, 91, 47, 47);
    }
    else if (instrumentType == Type::SemiHollow)
    {
        juce::Path opening;
        opening.startNewSubPath (83, 83);
        opening.cubicTo (111, 75, 94, 99, 116, 104);
        opening.cubicTo (94, 106, 99, 88, 83, 83);
        g.setColour (juce::Colour (0xff352016));
        g.fillPath (opening);
    }

    juce::Path neck;
    neck.startNewSubPath (264, 94);
    neck.lineTo (702, 102);
    neck.lineTo (702, 128);
    neck.lineTo (264, 137);
    neck.closeSubPath();
    g.setColour (juce::Colour (0xff513522));
    g.fillPath (neck, juce::AffineTransform::translation (0, 3));
    juce::ColourGradient fretboard (juce::Colour (0xff443025), 260, 95,
                                    juce::Colour (0xff211a17), 700, 137, false);
    g.setGradientFill (fretboard);
    g.fillPath (neck);
    g.setColour (juce::Colour (0xff9b7655));
    g.strokePath (neck, juce::PathStrokeType (1.0f));

    for (int fret = 1; fret <= 22; ++fret)
    {
        const float fx = 702.0f - 438.0f * (1.0f - std::exp2 (-fret / 12.0f));
        const float half = 13.0f + (702.0f - fx) / 438.0f * 8.5f;
        g.setColour (juce::Colour (0xffaa9a83));
        g.drawLine (fx, 115.0f - half, fx, 115.0f + half, 1.15f);
        if (fret == 3 || fret == 5 || fret == 7 || fret == 9 || fret == 12
            || fret == 15 || fret == 17 || fret == 19 || fret == 21)
        {
            const float markerX = fx + 4.0f;
            g.setColour (juce::Colour (0xffcfb992));
            g.fillEllipse (markerX, 113.0f, 3.0f, 3.0f);
        }
    }

    juce::Path head;
    head.startNewSubPath (699, 102);
    head.lineTo (744, 91);
    head.lineTo (755, 102);
    head.lineTo (749, 127);
    head.lineTo (699, 128);
    head.closeSubPath();
    g.setColour (juce::Colour (0xffa96938));
    g.fillPath (head);
    g.setColour (juce::Colour (0xffe0a765));
    g.strokePath (head, juce::PathStrokeType (1.2f));
    for (int peg = 0; peg < 3; ++peg)
    {
        const float px = 714.0f + 13.0f * peg;
        g.setColour (juce::Colour (0xffaaa69b));
        g.fillRoundedRectangle (px, 88.0f - peg * 1.5f, 6, 7, 2);
        g.fillRoundedRectangle (px, 130.0f, 6, 7, 2);
    }

    if (! acoustic)
    {
        for (const float px : { 183.0f, 226.0f })
        {
            g.setColour (juce::Colour (0xff211e1c));
            g.fillRoundedRectangle (px, 91, 13, 48, 3);
            g.setColour (juce::Colour (0xff817970));
            g.drawRoundedRectangle (px + 1, 92, 11, 46, 2, 0.8f);
            for (int pole = 0; pole < 6; ++pole)
                g.fillEllipse (px + 4.5f, 96.0f + 7.0f * pole, 4, 4);
        }
    }

    g.setColour (juce::Colour (0xff5a5045));
    g.fillRoundedRectangle (143, 91, 12, 48, 2);
    g.setColour (juce::Colour (0xffd2bb98));
    g.fillRect (699, 101, 3, 28);
    for (int string = 0; string < 6; ++string)
    {
        const float sy = 96.0f + 7.6f * string;
        const float ey = 104.0f + 4.4f * string;
        g.setColour (juce::Colour (0xffe6d5b6).withAlpha (0.88f));
        g.drawLine (149, sy, 701, ey, 0.55f + 0.14f * (5 - string));
    }
    if (signalLevel > 0.001f)
    {
        g.setColour (accent.withAlpha (0.12f * signalLevel));
        g.strokePath (body, juce::PathStrokeType (3.0f));
    }
    g.restoreState();
}

void SignalDisplay::setFrame (const Frame& frame)
{
    samples = frame;
    repaint();
}

void SignalDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    if (area.getWidth() < 20 || area.getHeight() < 20)
        return;

    g.setColour (juce::Colour (0xff0c1219));
    g.fillRoundedRectangle (area, 8.0f);
    const auto graph = area.reduced (10.0f, 7.0f);
    g.setColour (border.withAlpha (0.8f));
    for (int i = 1; i < 8; ++i)
    {
        const float x = graph.getX() + graph.getWidth() * i / 8.0f;
        g.drawVerticalLine (juce::roundToInt (x), graph.getY(), graph.getBottom());
    }
    g.drawHorizontalLine (juce::roundToInt (graph.getCentreY()), graph.getX(), graph.getRight());

    juce::Path trace;
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        const float x = graph.getX() + graph.getWidth() * static_cast<float> (i)
                                        / static_cast<float> (samples.size() - 1);
        const float value = std::isfinite (samples[i]) ? std::clamp (samples[i], -1.0f, 1.0f) : 0.0f;
        const float y = graph.getCentreY() - value * graph.getHeight() * 0.42f;
        if (i == 0) trace.startNewSubPath (x, y);
        else trace.lineTo (x, y);
    }
    g.setColour (accent.withAlpha (0.2f));
    g.strokePath (trace, juce::PathStrokeType (4.0f));
    g.setColour (accent);
    g.strokePath (trace, juce::PathStrokeType (1.3f));
}

VelvetStringEditor::VelvetStringEditor (VelvetStringAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), processor (p)
{
    setOpaque (true);
    setResizable (true, true);
    setResizeLimits (740, 610, 1380, 1140);

    for (auto* component : { static_cast<juce::Component*> (&instrumentView),
                             static_cast<juce::Component*> (&signalDisplay),
                             static_cast<juce::Component*> (&presetSelector),
                             static_cast<juce::Component*> (&previousPreset),
                             static_cast<juce::Component*> (&nextPreset),
                             static_cast<juce::Component*> (&articulationButton),
                             &articulationPanel })
        addAndMakeVisible (component);

    articulationPanel.setVisible (false);
    presetSelector.setColour (juce::ComboBox::backgroundColourId, panel);
    presetSelector.setColour (juce::ComboBox::textColourId, textColour);
    presetSelector.setColour (juce::ComboBox::outlineColourId, border);
    presetSelector.setColour (juce::ComboBox::arrowColourId, accent);
    for (int i = 0; i < 3; ++i)
        presetSelector.addItem (presets[i].name, i + 1);
    presetSelector.setTextWhenNothingSelected ("Personalizado");
    presetSelector.setSelectedId (0, juce::dontSendNotification);
    presetSelector.onChange = [this]
    {
        const int index = presetSelector.getSelectedId() - 1;
        if (index < 0 || index >= 3)
            return;
        auto& state = processor.getParameterState();
        applyParameter (state, InstrumentParameters::brightness, presets[index].brightness);
        applyParameter (state, InstrumentParameters::damping, presets[index].damping);
        const auto& preset = presets[index];
        applyParameter (state, InstrumentParameters::outputLevel, preset.level);
        applyParameter (state, InstrumentParameters::instrument, preset.instrument);
        applyParameter (state, InstrumentParameters::chorus, preset.chorus);
        applyParameter (state, InstrumentParameters::delay, preset.delay);
        applyParameter (state, InstrumentParameters::reverb, preset.reverb);
        applyParameter (state, InstrumentParameters::effectMix, preset.mix);
        applyParameter (state, InstrumentParameters::palmMute, preset.mute);
        applyParameter (state, InstrumentParameters::vibrato, preset.vibrato);
        applyParameter (state, InstrumentParameters::vibratoRate, preset.rate);
        applyParameter (state, InstrumentParameters::humanize, preset.humanize);
    };

    auto movePreset = [this] (int direction)
    {
        const int selected = presetSelector.getSelectedId();
        if (selected == 0)
            presetSelector.setSelectedId (direction > 0 ? 1 : 3);
        else
            presetSelector.setSelectedId ((selected - 1 + direction + 3) % 3 + 1);
    };
    previousPreset.onClick = [movePreset] { movePreset (-1); };
    nextPreset.onClick = [movePreset] { movePreset (1); };
    articulationButton.onClick = [this] { showArticulations (! articulationPanel.isVisible()); };

    for (auto* button : { &previousPreset, &nextPreset, &articulationButton })
    {
        button->setColour (juce::TextButton::buttonColourId, panel);
        button->setColour (juce::TextButton::textColourOffId, textColour);
    }

    configureKnob (brightnessKnob, brightnessLabel, "BRILHO");
    configureKnob (dampingKnob, dampingLabel, "AMORTECIMENTO");
    configureKnob (outputKnob, outputLabel, "VOLUME");

    auto& state = processor.getParameterState();
    brightnessAttachment = std::make_unique<SliderAttachment> (state, InstrumentParameters::brightness, brightnessKnob);
    dampingAttachment = std::make_unique<SliderAttachment> (state, InstrumentParameters::damping, dampingKnob);
    outputAttachment = std::make_unique<SliderAttachment> (state, InstrumentParameters::outputLevel, outputKnob);
    instrumentSelector.addItem ("Eletrica A", 1);
    instrumentSelector.addItem ("Eletrica B", 2);
    instrumentSelector.addItem ("Nylon", 3);
    instrumentSelector.addItem ("Aco", 4);
    instrumentSelector.setColour (juce::ComboBox::backgroundColourId, panel);
    instrumentSelector.setColour (juce::ComboBox::textColourId, textColour);
    instrumentSelector.setColour (juce::ComboBox::outlineColourId, border);
    instrumentSelector.setColour (juce::ComboBox::arrowColourId, accent);
    addAndMakeVisible (instrumentSelector);
    instrumentAttachment = std::make_unique<ComboAttachment> (state, InstrumentParameters::instrument, instrumentSelector);

    constexpr const char* effectIds[] { InstrumentParameters::chorus, InstrumentParameters::delay,
                                       InstrumentParameters::reverb, InstrumentParameters::effectMix };
    constexpr const char* effectNames[] { "CHORUS", "DELAY", "REVERB", "MIX FX" };
    constexpr const char* articulationIds[] { InstrumentParameters::slide, InstrumentParameters::legato,
        InstrumentParameters::fretNoise, InstrumentParameters::palmMute, InstrumentParameters::vibrato,
        InstrumentParameters::vibratoRate, InstrumentParameters::humanize };
    constexpr const char* articulationNames[] { "SLIDE", "LEGATO", "RUIDO", "PALM MUTE",
                                               "VIBRATO", "TAXA", "HUMANIZAR" };
    for (std::size_t i = 0; i < effectKnobs.size(); ++i)
    {
        configureKnob (effectKnobs[i], effectLabels[i], effectNames[i]);
        effectAttachments[i] = std::make_unique<SliderAttachment> (state, effectIds[i], effectKnobs[i]);
    }
    for (std::size_t i = 0; i < articulationKnobs.size(); ++i)
    {
        configureKnob (articulationKnobs[i], articulationLabels[i], articulationNames[i]);
        articulationAttachments[i] = std::make_unique<SliderAttachment> (state, articulationIds[i], articulationKnobs[i]);
        articulationKnobs[i].setVisible (false);
        articulationLabels[i].setVisible (false);
    }

    rhythmSelector.addItem ("Manual", 1);
    rhythmSelector.addItem ("Arpejo", 2);
    rhythmSelector.addItem ("Batida A", 3);
    rhythmSelector.addItem ("Batida B", 4);
    divisionSelector.addItem ("Seminima", 1);
    divisionSelector.addItem ("Colcheia", 2);
    divisionSelector.addItem ("Pontuada", 3);
    divisionSelector.addItem ("Semicolcheia", 4);
    for (auto* selector : { &rhythmSelector, &divisionSelector })
    {
        selector->setColour (juce::ComboBox::backgroundColourId, panel);
        selector->setColour (juce::ComboBox::textColourId, textColour);
        selector->setColour (juce::ComboBox::outlineColourId, border);
        selector->setColour (juce::ComboBox::arrowColourId, accent);
        addAndMakeVisible (selector);
        selector->setVisible (false);
    }
    rhythmAttachment = std::make_unique<ComboAttachment> (state, InstrumentParameters::rhythmMode, rhythmSelector);
    divisionAttachment = std::make_unique<ComboAttachment> (state, InstrumentParameters::rhythmDivision, divisionSelector);
    instrumentView.setType (InstrumentView::Type::SemiHollow);
    bankStatus = processor.getSampleBankStatusText();
    for (int i = 1; i < 4; ++i)
        instrumentSelector.setItemEnabled (i + 1, processor.hasInstrumentBank (i));
    setSize (920, 760);
    startTimerHz (60);
}

VelvetStringEditor::~VelvetStringEditor()
{
    stopTimer();
    brightnessKnob.setLookAndFeel (nullptr);
    dampingKnob.setLookAndFeel (nullptr);
    outputKnob.setLookAndFeel (nullptr);
    for (auto& knob : effectKnobs) knob.setLookAndFeel (nullptr);
    for (auto& knob : articulationKnobs) knob.setLookAndFeel (nullptr);
}

void VelvetStringEditor::configureKnob (juce::Slider& slider, juce::Label& label,
                                         const juce::String& text)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 82, 20);
    slider.setColour (juce::Slider::textBoxTextColourId, textColour);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setLookAndFeel (&rotaryStyle);
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, muted);
    label.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    addAndMakeVisible (slider);
    addAndMakeVisible (label);
}

void VelvetStringEditor::showArticulations (bool show)
{
    articulationPanel.setVisible (show);
    instrumentView.setVisible (! show);
    signalDisplay.setVisible (! show);
    instrumentSelector.setVisible (! show);
    rhythmSelector.setVisible (show);
    divisionSelector.setVisible (show);
    for (std::size_t i = 0; i < articulationKnobs.size(); ++i)
    {
        articulationKnobs[i].setVisible (show);
        articulationLabels[i].setVisible (show);
    }
    articulationButton.setButtonText (show ? "Voltar" : "Articulacoes");
    repaint();
}

void VelvetStringEditor::timerCallback()
{
    SignalDisplay::Frame frame {};
    processor.getSignalFrame (frame);
    signalDisplay.setFrame (frame);
    float peak = 0.0f;
    for (const auto value : frame) peak = std::max (peak, std::abs (value));
    instrumentView.setSignalLevel (std::min (1.0f, peak));

    if (auto* instrument = processor.getParameterState().getRawParameterValue (InstrumentParameters::instrument))
    {
        const auto index = std::clamp (juce::roundToInt (instrument->load()), 0, 3);
        constexpr InstrumentView::Type types[] { InstrumentView::Type::Electric, InstrumentView::Type::SemiHollow,
                                                 InstrumentView::Type::Nylon, InstrumentView::Type::Steel };
        instrumentView.setType (types[index]);
    }

    const auto status = processor.getSampleBankStatusText();
    if (bankStatus != status)
    {
        bankStatus = status;
        for (int i = 1; i < 4; ++i)
        instrumentSelector.setItemEnabled (i + 1, processor.hasInstrumentBank (i));
        repaint();
    }
}

void VelvetStringEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    if (getWidth() <= 0 || getHeight() <= 0)
        return;

    g.saveState();
    g.addTransform (juce::AffineTransform::scale (getWidth() / 920.0f, getHeight() / 760.0f));

    // Subtle, deterministic grain on the studio background.
    std::uint32_t seed = 18371u;
    g.setColour (juce::Colours::white.withAlpha (0.035f));
    for (int i = 0; i < 5500; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        const float x = static_cast<float> (seed % 920u);
        seed = seed * 1664525u + 1013904223u;
        g.fillRect (x, static_cast<float> (seed % 760u), 1.0f, 1.0f);
    }

    drawCaption (g, "VELVET STRING", { 25, 12, 250, 34 }, 23.0f, textColour);
    drawCaption (g, "STUDIO  /  INSTRUMENT", { 27, 45, 245, 19 }, 10.0f, accent);
    drawPanel (g, { 24, 82, 872, 256 });
    drawCaption (g, articulationPanel.isVisible() ? "ARTICULACOES" : "INSTRUMENTO  /  ELETRICA",
                 { 42, 88, 430, 23 }, 11.0f, muted);

    if (articulationPanel.isVisible())
    {
        drawCaption (g, "EXECUCAO  /  EXPRESSAO", { 45, 110, 430, 22 }, 11.0f, accent);
        drawCaption (g, "RITMO", { 203, 283, 78, 29 }, 10.0f, muted);
        drawCaption (g, "DIVISAO", { 465, 283, 80, 29 }, 10.0f, muted);
    }
    else
    {
        drawCaption (g, bankStatus, { 290, 88, 280, 22 }, 10.0f, accent);
        drawPanel (g, { 24, 350, 872, 78 });
        drawCaption (g, "SINAL", { 40, 354, 90, 18 }, 10.0f, muted);
    }

    drawPanel (g, { 24, 440, 872, 154 });
    drawCaption (g, "CONTROLES DE TIMBRE", { 40, 442, 300, 19 }, 10.0f, muted);
    drawPanel (g, { 24, 604, 872, 142 });
    drawCaption (g, "ESPACO  /  EFEITOS", { 40, 606, 300, 19 }, 10.0f, muted);
    g.restoreState();
}

void VelvetStringEditor::resized()
{
    const float sx = getWidth() / 920.0f;
    const float sy = getHeight() / 760.0f;
    auto bounds = [sx, sy] (int x, int y, int w, int h)
    {
        return juce::Rectangle<int> (juce::roundToInt (x * sx), juce::roundToInt (y * sy),
                                    juce::roundToInt (w * sx), juce::roundToInt (h * sy));
    };

    previousPreset.setBounds (bounds (296, 23, 34, 34));
    presetSelector.setBounds (bounds (336, 23, 238, 34));
    nextPreset.setBounds (bounds (580, 23, 34, 34));
    articulationButton.setBounds (bounds (690, 23, 190, 34));
    instrumentView.setBounds (bounds (44, 111, 832, 216));
    articulationPanel.setBounds (bounds (42, 113, 834, 211));
    instrumentSelector.setBounds (bounds (650, 87, 220, 24));
    signalDisplay.setBounds (bounds (40, 373, 840, 45));

    brightnessLabel.setBounds (bounds (100, 459, 180, 17));
    dampingLabel.setBounds (bounds (370, 459, 180, 17));
    outputLabel.setBounds (bounds (640, 459, 180, 17));
    brightnessKnob.setBounds (bounds (135, 477, 110, 111));
    dampingKnob.setBounds (bounds (405, 477, 110, 111));
    outputKnob.setBounds (bounds (675, 477, 110, 111));

    for (std::size_t i = 0; i < effectKnobs.size(); ++i)
    {
        const int centre = 155 + static_cast<int> (i) * 203;
        effectLabels[i].setBounds (bounds (centre - 80, 624, 160, 16));
        effectKnobs[i].setBounds (bounds (centre - 52, 640, 104, 101));
    }
    for (std::size_t i = 0; i < articulationKnobs.size(); ++i)
    {
        const int centre = 100 + static_cast<int> (i) * 120;
        articulationLabels[i].setBounds (bounds (centre - 57, 134, 114, 20));
        articulationKnobs[i].setBounds (bounds (centre - 47, 155, 94, 109));
    }
    rhythmSelector.setBounds (bounds (280, 283, 155, 29));
    divisionSelector.setBounds (bounds (545, 283, 155, 29));
}
