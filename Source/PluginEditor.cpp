#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

//==============================================================================
DrumLook::DrumLook()
{
    setColour (juce::TextButton::buttonColourId, theme::panel);
    setColour (juce::TextButton::buttonOnColourId, theme::accent.withAlpha (0.85f));
    setColour (juce::TextButton::textColourOffId, theme::textDim);
    setColour (juce::TextButton::textColourOnId, juce::Colour (0xff0a0c10));

    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white.withAlpha (0.9f));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
}

void DrumLook::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                 float sliderPos, float startAngle, float endAngle,
                                 juce::Slider& s)
{
    const bool on = s.isEnabled();
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
    const float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const float trackW = 4.0f;
    const float arcR = radius - trackW;

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff262c38));
    g.strokePath (track, juce::PathStrokeType (trackW, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (on ? theme::accent : theme::textDim.withAlpha (0.5f));
    g.strokePath (value, juce::PathStrokeType (trackW, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    const float r2 = radius * 0.62f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff343b49), centre.x, centre.y - r2,
                                             juce::Colour (0xff171b22), centre.x, centre.y + r2, false));
    g.fillEllipse (centre.x - r2, centre.y - r2, r2 * 2.0f, r2 * 2.0f);
    g.setColour (theme::panelEdge);
    g.drawEllipse (centre.x - r2, centre.y - r2, r2 * 2.0f, r2 * 2.0f, 1.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -r2 + 2.0f, 3.0f, r2 * 0.5f, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (0.92f));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

//==============================================================================
KnobComponent::KnobComponent (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                              const juce::String& title, const juce::String& suffix, int decimals)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f, true);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
    slider.setTextValueSuffix (suffix);
    slider.setNumDecimalPlacesToDisplay (decimals);

    if (auto* param = apvts.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    label.setText (title, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, theme::textDim);

    addAndMakeVisible (slider);
    addAndMakeVisible (label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
}

void KnobComponent::resized()
{
    auto b = getLocalBounds();
    label.setBounds (b.removeFromTop (20));
    slider.setBounds (b);
}

//==============================================================================
void TailView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0d0f14));
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);

    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const int mode = (int) std::lround (get ("mode"));
    const float decay = std::max (0.05f, get ("decay"));
    const float preMs = get ("predelay");
    const float size = get ("size");
    const float gateMs = get ("gate");

    auto area = b.reduced (18.0f, 30.0f);
    const float tPre = preMs * 0.001f;
    const float tGateEnd = tPre + gateMs * 0.001f;
    const float tEnd = (mode == 2) ? tGateEnd : tPre + decay;
    const float tMax = std::max (0.5f, tEnd * 1.15f);

    auto xAt = [&] (float t) { return area.getX() + (t / tMax) * area.getWidth(); };
    auto yAt = [&] (float a) { return area.getBottom() - a * area.getHeight(); };

    // time grid
    const float step = tMax > 3.0f ? 1.0f : 0.5f;
    g.setFont (11.0f);
    for (float t = 0.0f; t <= tMax; t += step)
    {
        g.setColour (juce::Colour (0xff1c2029));
        g.drawLine (xAt (t), area.getY(), xAt (t), area.getBottom(), 1.0f);
        g.setColour (theme::textDim);
        g.drawText (juce::String (t, 1) + " s",
                    juce::Rectangle<float> (xAt (t) - 20.0f, area.getBottom() + 4.0f, 40.0f, 14.0f),
                    juce::Justification::centred, false);
    }

    // early reflections
    static const float erMs[6] = { 7.1f, 13.3f, 19.7f, 29.3f, 37.1f, 47.9f };
    static const float erGain[6] = { 0.80f, 0.65f, 0.55f, 0.45f, 0.35f, 0.28f };
    static const float erScale[3] = { 1.0f, 0.45f, 1.1f };
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    for (int i = 0; i < 6; ++i)
    {
        const float x = xAt (tPre + erMs[i] * 0.001f * size);
        g.drawLine (x, yAt (0.0f), x, yAt (0.9f * erGain[i] * erScale[std::clamp (mode, 0, 2)]), 2.0f);
    }

    // late tail envelope
    const float tStop = std::min (tEnd, tMax);
    juce::Path stroke, fill;
    fill.startNewSubPath (xAt (tPre), yAt (0.0f));
    const int steps = 160;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = tPre + (tStop - tPre) * (float) i / (float) steps;
        const float a = 0.8f * std::pow (10.0f, -3.0f * (t - tPre) / decay);
        const float px = xAt (t), py = yAt (a);
        fill.lineTo (px, py);
        if (i == 0)
            stroke.startNewSubPath (px, py);
        else
            stroke.lineTo (px, py);
    }
    fill.lineTo (xAt (tStop), yAt (0.0f));
    fill.closeSubPath();

    const float glow = 0.18f + 0.5f * std::clamp (live, 0.0f, 1.0f);
    g.setGradientFill (juce::ColourGradient (theme::accent.withAlpha (glow), 0.0f, area.getY(),
                                             theme::accent.withAlpha (0.02f), 0.0f, area.getBottom(), false));
    g.fillPath (fill);
    g.setColour (theme::accent);
    g.strokePath (stroke, juce::PathStrokeType (2.0f));

    if (mode == 2)
    {
        g.setColour (theme::orange);
        g.drawLine (xAt (tGateEnd), area.getY(), xAt (tGateEnd), area.getBottom(), 1.5f);
    }

    static const char* modeNames[3] = { "ROOM", "PLATE", "GATED" };
    g.setColour (theme::textDim);
    g.setFont (13.0f);
    g.drawText (juce::String (modeNames[std::clamp (mode, 0, 2)]) + "   RT60 " + juce::String (decay, 2) + " s",
                juce::Rectangle<float> (b.getX() + 18.0f, b.getY() + 8.0f, 300.0f, 18.0f),
                juce::Justification::centredLeft, false);
}

//==============================================================================
DrumRoomAudioProcessorEditor::DrumRoomAudioProcessorEditor (DrumRoomAudioProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      tail (p.apvts),
      modeAttachment (*p.apvts.getParameter ("mode"),
                      [this] (float v) { updateModeButtons ((int) std::lround (v)); })
{
    setLookAndFeel (&look);
    addAndMakeVisible (tail);

    static const char* modeNames[3] = { "ROOM", "PLATE", "GATED" };
    for (int i = 0; i < 3; ++i)
    {
        modeButtons[(size_t) i].setButtonText (modeNames[i]);
        modeButtons[(size_t) i].onClick = [this, i] { modeAttachment.setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (modeButtons[(size_t) i]);
    }

    struct Def
    {
        const char* id;
        const char* title;
        const char* suffix;
        int decimals;
    };
    static const Def defs[9] = {
        { "predelay", "PRE-DELAY", " ms", 1 },
        { "decay", "DECAY", " s", 2 },
        { "size", "SIZE", " x", 2 },
        { "damping", "DAMPING", " %", 0 },
        { "lowcut", "LOW CUT", " Hz", 0 },
        { "highcut", "HIGH CUT", " Hz", 0 },
        { "duck", "DUCK", " %", 0 },
        { "gate", "GATE", " ms", 0 },
        { "mix", "MIX", " %", 0 },
    };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobs[i] = std::make_unique<KnobComponent> (p.apvts, defs[i].id, defs[i].title,
                                                    defs[i].suffix, defs[i].decimals);
        addAndMakeVisible (*knobs[i]);
    }

    setSize (940, 540);
    modeAttachment.sendInitialUpdate();
    startTimerHz (30);
}

DrumRoomAudioProcessorEditor::~DrumRoomAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DrumRoomAudioProcessorEditor::updateModeButtons (int mode)
{
    for (int i = 0; i < 3; ++i)
        modeButtons[(size_t) i].setToggleState (i == mode, juce::dontSendNotification);

    // The gate knob only matters in Gated mode.
    const bool gateOn = (mode == 2);
    knobs[7]->setEnabled (gateOn);
    knobs[7]->setAlpha (gateOn ? 1.0f : 0.35f);
    repaint();
}

void DrumRoomAudioProcessorEditor::timerCallback()
{
    const float w = proc.wetLevel.load();
    liveLevel = std::max (w, liveLevel * 0.9f);
    tail.setLive (std::min (1.0f, liveLevel * 2.5f));
}

void DrumRoomAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (theme::bgTop, 0.0f, 0.0f,
                                             theme::bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();

    g.setColour (juce::Colours::white);
    g.setFont (24.0f);
    g.drawText ("DRUMROOM", juce::Rectangle<int> (24, 14, 260, 34), juce::Justification::centredLeft, false);

    g.setColour (theme::textDim);
    g.setFont (12.0f);
    g.drawText ("drum reverb  -  v0.1", juce::Rectangle<int> (178, 22, 200, 20),
                juce::Justification::centredLeft, false);
}

void DrumRoomAudioProcessorEditor::resized()
{
    auto header = getLocalBounds().removeFromTop (64).reduced (24, 14);
    auto btnArea = header.removeFromRight (3 * 90);
    for (size_t i = 0; i < 3; ++i)
        modeButtons[i].setBounds (btnArea.removeFromLeft (90).reduced (4, 0));

    auto content = getLocalBounds().reduced (24, 0);
    content.removeFromTop (64);
    tail.setBounds (content.removeFromTop (230));
    content.removeFromTop (20);

    auto row = content.removeFromTop (190);
    const int kw = row.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
        k->setBounds (row.removeFromLeft (kw));
}
