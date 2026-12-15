#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
struct RoomPreset
{
    const char* name;
    float w, d, h, absorb;
};

const RoomPreset presets[] = {
    { "Small Live Room", 5.5f, 4.5f, 2.8f, 18.0f },
    { "Studio A Live Room", 9.0f, 7.0f, 4.5f, 22.0f },
    { "Drum Booth (dead)", 3.0f, 2.6f, 2.4f, 55.0f },
    { "Tiled Bathroom", 2.8f, 2.4f, 2.6f, 5.0f },
    { "Concrete Garage", 6.5f, 6.0f, 2.6f, 8.0f },
    { "Rehearsal Hall", 15.0f, 10.0f, 7.0f, 20.0f },
    { "Concert Hall", 30.0f, 20.0f, 14.0f, 18.0f },
    { "Warehouse", 28.0f, 18.0f, 8.0f, 10.0f },
    { "Cathedral", 45.0f, 22.0f, 24.0f, 6.0f },
};
constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
} // namespace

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

    setColour (juce::ComboBox::backgroundColourId, theme::panel);
    setColour (juce::ComboBox::textColourId, juce::Colours::white.withAlpha (0.9f));
    setColour (juce::ComboBox::outlineColourId, theme::panelEdge);
    setColour (juce::ComboBox::arrowColourId, theme::accent);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff14171d));
    setColour (juce::PopupMenu::textColourId, juce::Colours::white.withAlpha (0.9f));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent.withAlpha (0.8f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xff0a0c10));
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

void DrumLook::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                 float sliderPos, float minSliderPos, float maxSliderPos,
                                 juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style != juce::Slider::LinearVertical)
    {
        juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos,
                                                style, s);
        return;
    }

    const bool on = s.isEnabled();
    const float cx = (float) x + (float) width * 0.5f;
    const float top = std::min (minSliderPos, maxSliderPos);
    const float bottom = std::max (minSliderPos, maxSliderPos);

    // groove, filled part and scale ticks
    g.setColour (juce::Colour (0xff0d0f14));
    g.fillRoundedRectangle (cx - 4.0f, top, 8.0f, bottom - top, 4.0f);
    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (cx - 4.0f, top, 8.0f, bottom - top, 4.0f, 1.0f);
    g.setColour (on ? theme::accent.withAlpha (0.9f) : theme::textDim.withAlpha (0.5f));
    g.fillRoundedRectangle (cx - 2.5f, sliderPos, 5.0f, std::max (0.0f, bottom - sliderPos), 2.5f);

    g.setColour (juce::Colours::white.withAlpha (0.18f));
    for (int i = 0; i <= 10; ++i)
    {
        const float ty = top + (bottom - top) * (float) i / 10.0f;
        g.drawLine (cx - 15.0f, ty, cx - 9.0f, ty, 1.0f);
        g.drawLine (cx + 9.0f, ty, cx + 15.0f, ty, 1.0f);
    }

    // cap
    const juce::Rectangle<float> cap (cx - 15.0f, sliderPos - 9.0f, 30.0f, 18.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a4150), cap.getX(), cap.getY(),
                                             juce::Colour (0xff1c2028), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (theme::panelEdge.brighter (0.3f));
    g.drawRoundedRectangle (cap, 3.0f, 1.0f);
    g.setColour (theme::accent);
    g.drawLine (cap.getX() + 4.0f, cap.getCentreY(), cap.getRight() - 4.0f, cap.getCentreY(), 2.0f);
}

//==============================================================================
KnobComponent::KnobComponent (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                              const juce::String& title, const juce::String& suffix, int decimals)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f, true);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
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
FaderComponent::FaderComponent (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                                const juce::String& title, const juce::String& suffix, int decimals)
{
    slider.setSliderStyle (juce::Slider::LinearVertical);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 18);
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

void FaderComponent::resized()
{
    auto b = getLocalBounds();
    label.setBounds (b.removeFromTop (20));
    slider.setBounds (b);
}

//==============================================================================
void MeterBar::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (theme::view);
    g.fillRoundedRectangle (b, 4.0f);
    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
    const auto inner = b.reduced (3.0f);

    if (kind == Kind::gainReduction)
    {
        const float f = std::clamp (value / 20.0f, 0.0f, 1.0f);
        g.setColour (theme::orange);
        g.fillRoundedRectangle (inner.withWidth (inner.getWidth() * f), 2.0f);

        g.setColour (juce::Colours::white.withAlpha (0.22f));
        for (int i = 1; i < 5; ++i)
        {
            const float tx = inner.getX() + inner.getWidth() * (float) i / 5.0f;
            g.drawLine (tx, inner.getY(), tx, inner.getBottom(), 1.0f);
        }

        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.setFont (11.0f);
        g.drawText ("GR " + juce::String (value, 1) + " dB", b.reduced (8.0f, 0.0f),
                    juce::Justification::centredLeft, false);
    }
    else
    {
        const float db = 20.0f * std::log10 (std::max (value, 1.0e-4f));
        const float f = std::clamp ((db + 60.0f) / 66.0f, 0.0f, 1.0f);
        const auto bar = inner.withTrimmedTop (inner.getHeight() * (1.0f - f));
        juce::ColourGradient grad (juce::Colour (0xffff4d4d), inner.getX(), inner.getY(),
                                   theme::accent, inner.getX(), inner.getBottom(), false);
        grad.addColour (0.18, theme::orange);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (bar, 2.0f);
    }
}

//==============================================================================
void ReflectionView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (theme::view);
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);

    const auto rp = proc.getRoomParams();
    const auto res = dr::computeRoom (rp);
    auto get = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const int mode = std::clamp ((int) std::lround (get ("mode")), 0, 2);
    const float preMs = get ("predelay");
    const float gateMs = get ("gate");
    const float directAmt = get ("direct") * 0.01f;
    const float T = std::clamp (res.rt60 * get ("decay"), 0.1f, 15.0f);
    const float tPre = preMs * 0.001f;

    static const float erScale[3] = { 1.0f, 0.3f, 1.0f };
    const float erS = erScale[mode];

    auto inner = b.reduced (18.0f, 12.0f);
    auto topPanel = inner.removeFromTop (inner.getHeight() * 0.5f - 6.0f);
    inner.removeFromTop (12.0f);
    auto botPanel = inner;

    g.setFont (12.0f);

    //---------------- early reflections ----------------
    g.setColour (theme::textDim);
    g.drawText ("EARLY REFLECTIONS", juce::Rectangle<float> (topPanel.getX(), topPanel.getY(), 180.0f, 16.0f),
                juce::Justification::centredLeft, false);
    g.setColour (theme::accent);
    g.drawText ("MIC A", juce::Rectangle<float> (topPanel.getRight() - 120.0f, topPanel.getY(), 56.0f, 16.0f),
                juce::Justification::centredRight, false);
    g.setColour (theme::orange);
    g.drawText ("MIC B", juce::Rectangle<float> (topPanel.getRight() - 60.0f, topPanel.getY(), 60.0f, 16.0f),
                juce::Justification::centredRight, false);

    auto plotT = topPanel.withTrimmedTop (20.0f).withTrimmedBottom (16.0f);

    float maxDelay = 0.03f;
    for (size_t m = 0; m < 2; ++m)
        for (int j = 0; j < res.mic[m].n; ++j)
            if (res.mic[m].gain[(size_t) j] * erS > 0.003f)
                maxDelay = std::max (maxDelay, res.mic[m].delay[(size_t) j]);

    const float tTop = std::clamp (maxDelay * 1.05f, 0.05f, 0.45f);
    const float tTopMax = tPre + tTop;
    auto xTop = [&] (float t) { return plotT.getX() + (t / tTopMax) * plotT.getWidth(); };

    const float stepT = tTop > 0.25f ? 0.1f : (tTop > 0.1f ? 0.05f : 0.02f);
    for (float t = 0.0f; t <= tTopMax; t += stepT)
    {
        g.setColour (juce::Colour (0xff1c2029));
        g.drawLine (xTop (t), plotT.getY(), xTop (t), plotT.getBottom(), 1.0f);
        g.setColour (theme::textDim);
        g.setFont (10.0f);
        g.drawText (juce::String ((int) std::lround (t * 1000.0f)) + " ms",
                    juce::Rectangle<float> (xTop (t) - 22.0f, plotT.getBottom() + 2.0f, 44.0f, 12.0f),
                    juce::Justification::centred, false);
    }

    auto stemH = [] (float gain) {
        const float db = 20.0f * std::log10 (std::max (std::abs (gain), 1.0e-5f));
        return std::clamp ((db + 60.0f) / 60.0f, 0.0f, 1.0f);
    };

    for (size_t m = 0; m < 2; ++m)
    {
        g.setColour ((m == 0 ? theme::accent : theme::orange).withAlpha (0.85f));
        for (int j = 0; j < res.mic[m].n; ++j)
        {
            const float t = tPre + res.mic[m].delay[(size_t) j];
            if (t > tTopMax)
                continue;
            const float h = stemH (res.mic[m].gain[(size_t) j] * erS);
            g.drawLine (xTop (t), plotT.getBottom(), xTop (t), plotT.getBottom() - h * plotT.getHeight(), 1.6f);
        }
    }

    if (directAmt > 0.001f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        for (size_t m = 0; m < 2; ++m)
        {
            const float t = tPre + res.mic[m].directDelay;
            if (t > tTopMax)
                continue;
            const float h = stemH (res.mic[m].directGain * directAmt);
            g.drawLine (xTop (t), plotT.getBottom(), xTop (t), plotT.getBottom() - h * plotT.getHeight(), 2.4f);
        }
    }

    //---------------- late tail ----------------
    g.setColour (theme::textDim);
    g.setFont (12.0f);
    g.drawText ("LATE TAIL    RT60 " + juce::String (T, 2) + " s",
                juce::Rectangle<float> (botPanel.getX(), botPanel.getY(), 260.0f, 16.0f),
                juce::Justification::centredLeft, false);

    auto plot = botPanel.withTrimmedTop (20.0f).withTrimmedBottom (16.0f);
    const float t0 = tPre + res.lateOnset;
    const float tGateEnd = gateMs * 0.001f;
    const float tEnd = (mode == 2) ? std::max (tGateEnd, t0 + 0.05f) : t0 + T;
    const float tMax = std::max (0.5f, tEnd * 1.15f);
    auto xAt = [&] (float t) { return plot.getX() + (t / tMax) * plot.getWidth(); };
    auto yAt = [&] (float a) { return plot.getBottom() - a * plot.getHeight(); };

    const float step = tMax > 3.0f ? 1.0f : 0.5f;
    for (float t = 0.0f; t <= tMax; t += step)
    {
        g.setColour (juce::Colour (0xff1c2029));
        g.drawLine (xAt (t), plot.getY(), xAt (t), plot.getBottom(), 1.0f);
        g.setColour (theme::textDim);
        g.setFont (10.0f);
        g.drawText (juce::String (t, 1) + " s",
                    juce::Rectangle<float> (xAt (t) - 20.0f, plot.getBottom() + 2.0f, 40.0f, 12.0f),
                    juce::Justification::centred, false);
    }

    const float tStop = std::min (tEnd, tMax);
    juce::Path stroke, fill;
    fill.startNewSubPath (xAt (t0), yAt (0.0f));
    const int steps = 160;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = t0 + (tStop - t0) * (float) i / (float) steps;
        const float a = 0.8f * std::pow (10.0f, -3.0f * (t - t0) / T);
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
    g.setGradientFill (juce::ColourGradient (theme::accent.withAlpha (glow), 0.0f, plot.getY(),
                                             theme::accent.withAlpha (0.02f), 0.0f, plot.getBottom(), false));
    g.fillPath (fill);
    g.setColour (theme::accent);
    g.strokePath (stroke, juce::PathStrokeType (2.0f));

    if (mode == 2)
    {
        g.setColour (theme::orange);
        g.drawLine (xAt (tGateEnd), plot.getY(), xAt (tGateEnd), plot.getBottom(), 1.5f);
    }
}

//==============================================================================
DrumRoomAudioProcessorEditor::DrumRoomAudioProcessorEditor (DrumRoomAudioProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      room3d (p),
      reflView (p),
      modeAttachment (*p.apvts.getParameter ("mode"),
                      [this] (float v) { updateModeButtons ((int) std::lround (v)); })
{
    setLookAndFeel (&look);
    addAndMakeVisible (room3d);
    addAndMakeVisible (reflView);

    static const char* modeNames[3] = { "ROOM", "PLATE", "GATED" };
    for (size_t i = 0; i < 3; ++i)
    {
        modeButtons[i].setButtonText (modeNames[i]);
        modeButtons[i].onClick = [this, i] { modeAttachment.setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (modeButtons[i]);
    }

    for (int i = 0; i < numPresets; ++i)
        presetBox.addItem (presets[i].name, i + 1);
    presetBox.setTextWhenNothingSelected ("Room preset");
    presetBox.onChange = [this] { applyPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    // microphone patterns
    const juce::StringArray patterns { "Omni", "Wide cardioid", "Cardioid", "Hypercardioid", "Figure-8" };
    patBoxA.addItemList (patterns, 1);
    patBoxB.addItemList (patterns, 1);
    addAndMakeVisible (patBoxA);
    addAndMakeVisible (patBoxB);
    patAttA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "patA", patBoxA);
    patAttB = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "patB", patBoxB);

    patLabelA.setText ("MIC A", juce::dontSendNotification);
    patLabelA.setColour (juce::Label::textColourId, theme::accent);
    patLabelB.setText ("MIC B", juce::dontSendNotification);
    patLabelB.setColour (juce::Label::textColourId, theme::orange);
    addAndMakeVisible (patLabelA);
    addAndMakeVisible (patLabelB);

    // bus compressor
    compOnButton.setClickingTogglesState (true);
    compRoomButton.setClickingTogglesState (true);
    compOnButton.setColour (juce::TextButton::buttonOnColourId, theme::orange);
    addAndMakeVisible (compOnButton);
    addAndMakeVisible (compRoomButton);
    compOnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "compOn", compOnButton);
    compRoomAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "compToRoom", compRoomButton);

    ratioBox.addItemList (juce::StringArray { "1.5:1", "2:1", "4:1", "10:1" }, 1);
    attackBox.addItemList (juce::StringArray { "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms" }, 1);
    releaseBox.addItemList (juce::StringArray { "0.1 s", "0.3 s", "0.6 s", "1.2 s", "Auto" }, 1);
    addAndMakeVisible (ratioBox);
    addAndMakeVisible (attackBox);
    addAndMakeVisible (releaseBox);
    ratioAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "compRatio", ratioBox);
    attackAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "compAttack", attackBox);
    releaseAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "compRelease", releaseBox);

    for (auto* l : { &ratioLabel, &attackLabel, &releaseLabel })
    {
        l->setColour (juce::Label::textColourId, theme::textDim);
        l->setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (*l);
    }
    ratioLabel.setText ("RATIO", juce::dontSendNotification);
    attackLabel.setText ("ATTACK", juce::dontSendNotification);
    releaseLabel.setText ("RELEASE", juce::dontSendNotification);
    addAndMakeVisible (grMeter);

    struct Def
    {
        const char* id;
        const char* title;
        const char* suffix;
        int decimals;
    };
    static const Def knobDefs[15] = {
        { "roomW", "WIDTH", " m", 1 },
        { "roomD", "DEPTH", " m", 1 },
        { "roomH", "HEIGHT", " m", 1 },
        { "absorb", "ABSORB", " %", 0 },
        { "predelay", "PRE-DELAY", " ms", 1 },
        { "decay", "DECAY", " x", 2 },
        { "damping", "DAMPING", " %", 0 },
        { "duck", "DUCK", " %", 0 },
        { "lowcut", "LOW CUT", " Hz", 0 },
        { "highcut", "HIGH CUT", " Hz", 0 },
        { "gate", "GATE", " ms", 0 },
        { "compThresh", "THRESH", " dB", 1 },
        { "compMakeup", "MAKEUP", " dB", 1 },
        { "compMix", "MIX", " %", 0 },
        { "compHpf", "SC HPF", " Hz", 0 },
    };
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobs[i] = std::make_unique<KnobComponent> (p.apvts, knobDefs[i].id, knobDefs[i].title,
                                                    knobDefs[i].suffix, knobDefs[i].decimals);
        addAndMakeVisible (*knobs[i]);
    }

    static const Def faderDefs[3] = {
        { "direct", "DIRECT", " %", 0 },
        { "mix", "MIX", " %", 0 },
        { "outGain", "OUT", " dB", 1 },
    };
    for (size_t i = 0; i < faders.size(); ++i)
    {
        faders[i] = std::make_unique<FaderComponent> (p.apvts, faderDefs[i].id, faderDefs[i].title,
                                                      faderDefs[i].suffix, faderDefs[i].decimals);
        addAndMakeVisible (*faders[i]);
    }
    addAndMakeVisible (outMeter);

    setSize (1240, 790);
    modeAttachment.sendInitialUpdate();
    compWasOn = compOnButton.getToggleState();
    updateCompEnabled();
    startTimerHz (30);
}

DrumRoomAudioProcessorEditor::~DrumRoomAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DrumRoomAudioProcessorEditor::applyPreset (int index)
{
    if (index < 0 || index >= numPresets)
        return;

    const auto& pr = presets[index];
    auto set = [this] (const char* id, float v) {
        if (auto* p = proc.apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
    };
    set ("roomW", pr.w);
    set ("roomD", pr.d);
    set ("roomH", pr.h);
    set ("absorb", pr.absorb);
}

void DrumRoomAudioProcessorEditor::updateModeButtons (int mode)
{
    for (size_t i = 0; i < 3; ++i)
        modeButtons[i].setToggleState ((int) i == mode, juce::dontSendNotification);

    // The gate knob (index 10) only matters in Gated mode.
    const bool gateOn = (mode == 2);
    knobs[10]->setEnabled (gateOn);
    knobs[10]->setAlpha (gateOn ? 1.0f : 0.35f);
    repaint();
}

void DrumRoomAudioProcessorEditor::updateCompEnabled()
{
    const bool on = compOnButton.getToggleState();
    const float a = on ? 1.0f : 0.4f;
    for (size_t i = 11; i < 15; ++i)
        knobs[i]->setAlpha (a);
    for (auto* c : std::initializer_list<juce::Component*> { &ratioBox, &attackBox, &releaseBox, &ratioLabel,
                                                              &attackLabel, &releaseLabel, &grMeter, &compRoomButton })
        c->setAlpha (a);
}

void DrumRoomAudioProcessorEditor::timerCallback()
{
    const float w = proc.wetLevel.load();
    liveLevel = std::max (w, liveLevel * 0.9f);
    reflView.setLive (std::min (1.0f, liveLevel * 2.5f));
    room3d.repaint();

    grShown = std::max (proc.grDb.load(), grShown * 0.9f);
    grMeter.setValue (grShown);
    outShown = std::max (proc.outLevel.load(), outShown * 0.92f);
    outMeter.setValue (outShown);

    if (compOnButton.getToggleState() != compWasOn)
    {
        compWasOn = compOnButton.getToggleState();
        updateCompEnabled();
    }
}

void DrumRoomAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (theme::bgTop, 0.0f, 0.0f,
                                             theme::bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();

    g.setColour (juce::Colours::white);
    g.setFont (24.0f);
    g.drawText ("DRUMROOM", juce::Rectangle<int> (24, 14, 150, 34), juce::Justification::centredLeft, false);
    g.setColour (theme::textDim);
    g.setFont (12.0f);
    g.drawText ("drum room reverb + bus compressor", juce::Rectangle<int> (24, 40, 250, 16),
                juce::Justification::centredLeft, false);

    auto drawPanel = [&] (juce::Rectangle<int> r, const char* title) {
        g.setColour (theme::card);
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
        g.setColour (theme::textDim);
        g.setFont (11.0f);
        g.drawText (title, r.getX() + 14, r.getY() + 8, r.getWidth() - 28, 14,
                    juce::Justification::centredLeft, false);
    };
    drawPanel (panelRoom, "ROOM & MICROPHONES");
    drawPanel (panelReverb, "REVERB");
    drawPanel (panelComp, "BUS COMPRESSOR");
    drawPanel (panelLevels, "LEVELS");
}

void DrumRoomAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (60).reduced (24, 12);
    auto btnArea = header.removeFromRight (3 * 90);
    for (size_t i = 0; i < 3; ++i)
        modeButtons[i].setBounds (btnArea.removeFromLeft (90).reduced (4, 0));
    header.removeFromLeft (276);
    presetBox.setBounds (header.removeFromLeft (230));

    auto content = area.reduced (24, 4);
    auto row1 = content.removeFromTop (410);
    room3d.setBounds (row1.removeFromLeft (700));
    row1.removeFromLeft (12);
    reflView.setBounds (row1);

    content.removeFromTop (12);
    auto row2 = content.removeFromTop (290);
    panelRoom = row2.removeFromLeft (280);
    row2.removeFromLeft (12);
    panelReverb = row2.removeFromLeft (360);
    row2.removeFromLeft (12);
    panelComp = row2.removeFromLeft (290);
    row2.removeFromLeft (12);
    panelLevels = row2;

    // room panel: 2x2 knobs, two microphone pattern selectors
    {
        auto r = panelRoom.reduced (10, 8);
        r.removeFromTop (22);
        auto k1 = r.removeFromTop (94);
        knobs[0]->setBounds (k1.removeFromLeft (130));
        knobs[1]->setBounds (k1);
        auto k2 = r.removeFromTop (94);
        knobs[2]->setBounds (k2.removeFromLeft (130));
        knobs[3]->setBounds (k2);
        r.removeFromTop (4);
        auto rowA = r.removeFromTop (28);
        patLabelA.setBounds (rowA.removeFromLeft (52));
        patBoxA.setBounds (rowA);
        auto rowB = r.removeFromTop (28);
        patLabelB.setBounds (rowB.removeFromLeft (52));
        patBoxB.setBounds (rowB);
    }

    // reverb panel: 4 + 3 knobs
    {
        auto r = panelReverb.reduced (10, 8);
        r.removeFromTop (22);
        const int rowH = r.getHeight() / 2;
        auto k1 = r.removeFromTop (rowH);
        const int kw = k1.getWidth() / 4;
        for (size_t i = 4; i < 8; ++i)
            knobs[i]->setBounds (k1.removeFromLeft (kw));
        for (size_t i = 8; i < 11; ++i)
            knobs[i]->setBounds (r.removeFromLeft (kw));
    }

    // bus compressor panel
    {
        auto r = panelComp.reduced (10, 8);
        auto title = r.removeFromTop (22);
        compOnButton.setBounds (title.removeFromRight (44));
        title.removeFromRight (6);
        compRoomButton.setBounds (title.removeFromRight (70));
        r.removeFromTop (6);
        grMeter.setBounds (r.removeFromTop (22));
        r.removeFromTop (6);
        auto kr = r.removeFromTop (126);
        const int kw = kr.getWidth() / 4;
        for (size_t i = 11; i < 15; ++i)
            knobs[i]->setBounds (kr.removeFromLeft (kw));
        r.removeFromTop (8);
        auto lab = r.removeFromTop (16);
        auto cmb = r.removeFromTop (28);
        const int cw = lab.getWidth() / 3;
        ratioLabel.setBounds (lab.removeFromLeft (cw));
        attackLabel.setBounds (lab.removeFromLeft (cw));
        releaseLabel.setBounds (lab);
        ratioBox.setBounds (cmb.removeFromLeft (cw).reduced (2, 0));
        attackBox.setBounds (cmb.removeFromLeft (cw).reduced (2, 0));
        releaseBox.setBounds (cmb.reduced (2, 0));
    }

    // levels panel: three faders and an output meter
    {
        auto r = panelLevels.reduced (10, 8);
        r.removeFromTop (22);
        for (auto& f : faders)
            f->setBounds (r.removeFromLeft (58));
        r.removeFromLeft (6);
        outMeter.setBounds (r.removeFromLeft (20).withTrimmedTop (22).withTrimmedBottom (24));
    }
}
