#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace theme
{
inline const juce::Colour accent (0xff3fd5c9);
inline const juce::Colour orange (0xffff8a4c);
inline const juce::Colour panel (0xff1b1f27);
inline const juce::Colour panelEdge (0xff2a303c);
inline const juce::Colour textDim (0xff8a93a3);
inline const juce::Colour bgTop (0xff151920);
inline const juce::Colour bgBottom (0xff0a0c10);
inline const juce::Colour view (0xff0d0f14);
} // namespace theme

// Custom look for rotary knobs, buttons and combo boxes.
class DrumLook : public juce::LookAndFeel_V4
{
public:
    DrumLook();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;
};

// One labelled knob attached to a parameter.
class KnobComponent : public juce::Component
{
public:
    KnobComponent (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                   const juce::String& title, const juce::String& suffix, int decimals);

    void resized() override;

private:
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Top-down view of the room: drag the kit and both microphones, drag the round handle to aim a mic.
class RoomView : public juce::Component
{
public:
    explicit RoomView (DrumRoomAudioProcessor& p) : proc (p) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    struct Layout
    {
        juce::Rectangle<float> room;
        float scale = 1.0f;  // pixels per metre
    };

    Layout computeLayout (const dr::RoomParams&) const;
    juce::Point<float> toPix (const Layout&, float xm, float ym) const;
    int hitTest (juce::Point<float>) const;
    void setParam (const char* id, float value);
    void endGestures();

    DrumRoomAudioProcessor& proc;
    int dragTarget = 0;  // 0 none, 1 kit, 2 mic A, 3 mic B, 4 aim A, 5 aim B
};

// Early reflections of both microphones (stems) and the late tail envelope, with live glow.
class ReflectionView : public juce::Component
{
public:
    explicit ReflectionView (DrumRoomAudioProcessor& p) : proc (p) {}

    void paint (juce::Graphics&) override;
    void setLive (float level)
    {
        live = level;
        repaint();
    }

private:
    DrumRoomAudioProcessor& proc;
    float live = 0.0f;
};

class DrumRoomAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit DrumRoomAudioProcessorEditor (DrumRoomAudioProcessor&);
    ~DrumRoomAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateModeButtons (int mode);
    void applyPreset (int index);

    DrumRoomAudioProcessor& proc;
    DrumLook look;
    RoomView roomView;
    ReflectionView reflView;

    std::array<juce::TextButton, 3> modeButtons;
    juce::ComboBox presetBox, patBoxA, patBoxB;
    juce::Label patLabelA, patLabelB;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> patAttA, patAttB;

    std::array<std::unique_ptr<KnobComponent>, 13> knobs;
    float liveLevel = 0.0f;
    int captionY = 0;

    // Must be declared last: its callback touches the buttons and knobs above.
    juce::ParameterAttachment modeAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumRoomAudioProcessorEditor)
};
