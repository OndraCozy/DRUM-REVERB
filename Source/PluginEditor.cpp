#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr float kPi = 3.14159265f;

inline float clampFrac (float f) { return std::clamp (f, 0.02f, 0.98f); }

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

//==============================================================================
KnobComponent::KnobComponent (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                              const juce::String& title, const juce::String& suffix, int decimals)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f, true);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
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
RoomView::Layout RoomView::computeLayout (const dr::RoomParams& rp) const
{
    Layout l;
    auto area = getLocalBounds().toFloat().reduced (20.0f, 34.0f);
    l.scale = std::min (area.getWidth() / std::max (1.0f, rp.W), area.getHeight() / std::max (1.0f, rp.D));
    const float w = rp.W * l.scale, h = rp.D * l.scale;
    l.room = juce::Rectangle<float> (area.getCentreX() - w * 0.5f, area.getCentreY() - h * 0.5f, w, h);
    return l;
}

juce::Point<float> RoomView::toPix (const Layout& l, float xm, float ym) const
{
    return { l.room.getX() + xm * l.scale, l.room.getY() + ym * l.scale };
}

void RoomView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (theme::view);
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);

    const auto rp = proc.getRoomParams();
    const auto lay = computeLayout (rp);
    const auto res = dr::computeRoom (rp);
    const float W = rp.W, D = rp.D;

    // floor + grid
    g.setColour (juce::Colour (0xff12151b));
    g.fillRect (lay.room);

    float step = 10.0f;
    for (float s : { 0.5f, 1.0f, 2.0f, 5.0f, 10.0f })
        if (s * lay.scale >= 26.0f)
        {
            step = s;
            break;
        }
    g.setColour (juce::Colour (0xff1c2029));
    for (float x = step; x < W; x += step)
        g.drawLine (toPix (lay, x, 0.0f).x, lay.room.getY(), toPix (lay, x, 0.0f).x, lay.room.getBottom(), 1.0f);
    for (float y = step; y < D; y += step)
        g.drawLine (lay.room.getX(), toPix (lay, 0.0f, y).y, lay.room.getRight(), toPix (lay, 0.0f, y).y, 1.0f);

    // walls
    g.setColour (theme::accent.withAlpha (0.45f));
    g.drawRect (lay.room, 3.0f);

    const float sx = clampFrac (rp.srcX) * W;
    const float sy = clampFrac (rp.srcY) * D;

    // direct path and first-order wall reflections (plan view) for each mic
    for (size_t m = 0; m < 2; ++m)
    {
        const juce::Colour c = (m == 0) ? theme::accent : theme::orange;
        const float mx = clampFrac (rp.micX[m]) * W;
        const float my = clampFrac (rp.micY[m]) * D;

        g.setColour (c.withAlpha (0.35f));
        g.drawLine (juce::Line<float> (toPix (lay, sx, sy), toPix (lay, mx, my)), 1.0f);

        const float imgX[4] = { -sx, 2.0f * W - sx, sx, sx };
        const float imgY[4] = { sy, sy, -sy, 2.0f * D - sy };
        for (int w = 0; w < 4; ++w)
        {
            float hx = 0.0f, hy = 0.0f;
            if (w < 2)
            {
                const float wallX = (w == 0) ? 0.0f : W;
                const float den = mx - imgX[w];
                if (std::abs (den) < 1.0e-4f)
                    continue;
                const float t = (wallX - imgX[w]) / den;
                hx = wallX;
                hy = imgY[w] + t * (my - imgY[w]);
            }
            else
            {
                const float wallY = (w == 2) ? 0.0f : D;
                const float den = my - imgY[w];
                if (std::abs (den) < 1.0e-4f)
                    continue;
                const float t = (wallY - imgY[w]) / den;
                hy = wallY;
                hx = imgX[w] + t * (mx - imgX[w]);
            }
            g.setColour (c.withAlpha (0.2f));
            g.drawLine (juce::Line<float> (toPix (lay, sx, sy), toPix (lay, hx, hy)), 1.0f);
            g.drawLine (juce::Line<float> (toPix (lay, hx, hy), toPix (lay, mx, my)), 1.0f);
        }
    }

    // microphones: polar pattern, capsule, aim handle
    for (size_t m = 0; m < 2; ++m)
    {
        const juce::Colour c = (m == 0) ? theme::accent : theme::orange;
        const auto mp = toPix (lay, clampFrac (rp.micX[m]) * W, clampFrac (rp.micY[m]) * D);
        const float phi = rp.micAng[m] * (kPi / 180.0f);
        const juce::Point<float> axis (std::sin (phi), -std::cos (phi));
        const juce::Point<float> perp (std::cos (phi), std::sin (phi));
        const float pa = dr::patternA (rp.pat[m]);

        juce::Path polar;
        for (int i = 0; i <= 72; ++i)
        {
            const float th = 2.0f * kPi * (float) i / 72.0f;
            const float r = std::abs (pa + (1.0f - pa) * std::cos (th)) * 30.0f;
            const juce::Point<float> pt = mp + axis * (r * std::cos (th)) + perp * (r * std::sin (th));
            if (i == 0)
                polar.startNewSubPath (pt);
            else
                polar.lineTo (pt);
        }
        polar.closeSubPath();
        g.setColour (c.withAlpha (0.16f));
        g.fillPath (polar);
        g.setColour (c.withAlpha (0.85f));
        g.strokePath (polar, juce::PathStrokeType (1.5f));

        const juce::Point<float> handle = mp + axis * 40.0f;
        g.setColour (c.withAlpha (0.5f));
        g.drawLine (juce::Line<float> (mp, handle), 1.0f);
        g.setColour (c);
        g.drawEllipse (handle.x - 5.0f, handle.y - 5.0f, 10.0f, 10.0f, 1.5f);

        g.fillEllipse (mp.x - 6.0f, mp.y - 6.0f, 12.0f, 12.0f);
        g.setColour (juce::Colour (0xff0a0c10));
        g.setFont (10.0f);
        g.drawText (m == 0 ? "A" : "B", juce::Rectangle<float> (mp.x - 6.0f, mp.y - 6.0f, 12.0f, 12.0f),
                    juce::Justification::centred, false);
    }

    // drum kit
    const auto kp = toPix (lay, sx, sy);
    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.fillEllipse (kp.x - 13.0f, kp.y - 13.0f, 26.0f, 26.0f);
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.drawEllipse (kp.x - 13.0f, kp.y - 13.0f, 26.0f, 26.0f, 1.5f);
    g.fillEllipse (kp.x - 4.0f, kp.y - 4.0f, 8.0f, 8.0f);
    g.setFont (10.0f);
    g.drawText ("KIT", juce::Rectangle<float> (kp.x - 20.0f, kp.y + 14.0f, 40.0f, 12.0f),
                juce::Justification::centred, false);

    // info
    g.setColour (theme::textDim);
    g.setFont (12.0f);
    g.drawText (juce::String (W, 1) + " x " + juce::String (D, 1) + " x " + juce::String (rp.H, 1)
                    + " m    V " + juce::String ((int) std::lround (res.volume)) + " m3    RT60 "
                    + juce::String (res.rt60, 2) + " s",
                juce::Rectangle<float> (b.getX() + 14.0f, b.getY() + 8.0f, b.getWidth() - 28.0f, 18.0f),
                juce::Justification::centredLeft, false);
    g.setFont (11.0f);
    g.drawText ("drag the kit and microphones, drag the ring to aim a mic",
                juce::Rectangle<float> (b.getX() + 14.0f, b.getBottom() - 24.0f, b.getWidth() - 28.0f, 16.0f),
                juce::Justification::centredLeft, false);
}

int RoomView::hitTest (juce::Point<float> p) const
{
    const auto rp = proc.getRoomParams();
    const auto lay = computeLayout (rp);
    auto P = [&] (float fx, float fy) { return toPix (lay, clampFrac (fx) * rp.W, clampFrac (fy) * rp.D); };

    for (size_t m = 0; m < 2; ++m)
    {
        const auto mp = P (rp.micX[m], rp.micY[m]);
        const float phi = rp.micAng[m] * (kPi / 180.0f);
        const juce::Point<float> handle = mp + juce::Point<float> (std::sin (phi), -std::cos (phi)) * 40.0f;
        if (p.getDistanceFrom (handle) < 10.0f)
            return 4 + (int) m;
    }
    for (size_t m = 0; m < 2; ++m)
        if (p.getDistanceFrom (P (rp.micX[m], rp.micY[m])) < 13.0f)
            return 2 + (int) m;
    if (p.getDistanceFrom (P (rp.srcX, rp.srcY)) < 15.0f)
        return 1;
    return 0;
}

void RoomView::setParam (const char* id, float value)
{
    if (auto* p = proc.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

namespace
{
template <typename Fn>
void forTargetParams (int target, Fn fn)
{
    switch (target)
    {
        case 1: fn ("srcX"); fn ("srcY"); break;
        case 2: fn ("micAx"); fn ("micAy"); break;
        case 3: fn ("micBx"); fn ("micBy"); break;
        case 4: fn ("micAang"); break;
        case 5: fn ("micBang"); break;
        default: break;
    }
}
} // namespace

void RoomView::mouseDown (const juce::MouseEvent& e)
{
    dragTarget = hitTest (e.position);
    forTargetParams (dragTarget, [this] (const char* id) {
        if (auto* p = proc.apvts.getParameter (id))
            p->beginChangeGesture();
    });
}

void RoomView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragTarget == 0)
        return;

    const auto rp = proc.getRoomParams();
    const auto lay = computeLayout (rp);
    const float fx = clampFrac ((e.position.x - lay.room.getX()) / (rp.W * lay.scale));
    const float fy = clampFrac ((e.position.y - lay.room.getY()) / (rp.D * lay.scale));

    switch (dragTarget)
    {
        case 1: setParam ("srcX", fx); setParam ("srcY", fy); break;
        case 2: setParam ("micAx", fx); setParam ("micAy", fy); break;
        case 3: setParam ("micBx", fx); setParam ("micBy", fy); break;
        case 4:
        case 5:
        {
            const size_t m = (size_t) (dragTarget - 4);
            const auto mp = toPix (lay, clampFrac (rp.micX[m]) * rp.W, clampFrac (rp.micY[m]) * rp.D);
            const juce::Point<float> d = e.position - mp;
            if (d.getDistanceFromOrigin() > 4.0f)
                setParam (m == 0 ? "micAang" : "micBang", std::atan2 (d.x, -d.y) * (180.0f / kPi));
            break;
        }
        default: break;
    }
}

void RoomView::mouseUp (const juce::MouseEvent&)
{
    endGestures();
}

void RoomView::endGestures()
{
    forTargetParams (dragTarget, [this] (const char* id) {
        if (auto* p = proc.apvts.getParameter (id))
            p->endChangeGesture();
    });
    dragTarget = 0;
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
      roomView (p),
      reflView (p),
      modeAttachment (*p.apvts.getParameter ("mode"),
                      [this] (float v) { updateModeButtons ((int) std::lround (v)); })
{
    setLookAndFeel (&look);
    addAndMakeVisible (roomView);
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

    struct Def
    {
        const char* id;
        const char* title;
        const char* suffix;
        int decimals;
    };
    static const Def defs[13] = {
        { "roomW", "WIDTH", " m", 1 },
        { "roomD", "DEPTH", " m", 1 },
        { "roomH", "HEIGHT", " m", 1 },
        { "absorb", "ABSORB", " %", 0 },
        { "predelay", "PRE-DELAY", " ms", 1 },
        { "decay", "DECAY", " x", 2 },
        { "damping", "DAMPING", " %", 0 },
        { "lowcut", "LOW CUT", " Hz", 0 },
        { "highcut", "HIGH CUT", " Hz", 0 },
        { "duck", "DUCK", " %", 0 },
        { "gate", "GATE", " ms", 0 },
        { "direct", "DIRECT", " %", 0 },
        { "mix", "MIX", " %", 0 },
    };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobs[i] = std::make_unique<KnobComponent> (p.apvts, defs[i].id, defs[i].title,
                                                    defs[i].suffix, defs[i].decimals);
        addAndMakeVisible (*knobs[i]);
    }

    setSize (1100, 680);
    modeAttachment.sendInitialUpdate();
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

void DrumRoomAudioProcessorEditor::timerCallback()
{
    const float w = proc.wetLevel.load();
    liveLevel = std::max (w, liveLevel * 0.9f);
    reflView.setLive (std::min (1.0f, liveLevel * 2.5f));
    roomView.repaint();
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
    g.drawText ("drum room reverb", juce::Rectangle<int> (176, 22, 150, 20),
                juce::Justification::centredLeft, false);

    struct Group
    {
        const char* name;
        size_t first, last;
    };
    static const Group groups[] = { { "ROOM", 0, 3 }, { "TAIL", 4, 6 }, { "FILTER", 7, 8 },
                                    { "DYNAMICS", 9, 10 }, { "OUTPUT", 11, 12 } };
    g.setFont (11.0f);
    for (const auto& grp : groups)
    {
        const int x0 = knobs[grp.first]->getX() + 8;
        const int x1 = knobs[grp.last]->getRight() - 8;
        g.setColour (theme::textDim);
        g.drawText (grp.name, x0, captionY, x1 - x0, 14, juce::Justification::centred, false);
        g.setColour (theme::panelEdge);
        g.drawLine ((float) x0, (float) captionY + 17.0f, (float) x1, (float) captionY + 17.0f, 1.0f);
    }
}

void DrumRoomAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (64).reduced (24, 14);
    auto btnArea = header.removeFromRight (3 * 90);
    for (size_t i = 0; i < 3; ++i)
        modeButtons[i].setBounds (btnArea.removeFromLeft (90).reduced (4, 0));
    header.removeFromLeft (316);
    presetBox.setBounds (header.removeFromLeft (230));

    auto content = area.reduced (24, 0);
    auto main = content.removeFromTop (330);
    roomView.setBounds (main.removeFromLeft (520));
    main.removeFromLeft (14);
    reflView.setBounds (main);

    content.removeFromTop (8);
    auto bar = content.removeFromTop (30);
    patLabelA.setBounds (bar.removeFromLeft (56));
    patBoxA.setBounds (bar.removeFromLeft (150));
    bar.removeFromLeft (24);
    patLabelB.setBounds (bar.removeFromLeft (56));
    patBoxB.setBounds (bar.removeFromLeft (150));

    content.removeFromTop (6);
    captionY = content.getY() + 4;
    content.removeFromTop (26);

    auto row = content.removeFromTop (190);
    const int kw = row.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
        k->setBounds (row.removeFromLeft (kw));
}
