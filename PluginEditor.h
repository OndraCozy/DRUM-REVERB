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
} // namespace theme

// Custom look for rotary knobs and mode buttons.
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

// Shows the shape of the reverb tail (pre-delay, early reflections, decay, gate) live.
class TailView : public juce::Component
{
public:
    explicit TailView (juce::AudioProcessorValueTreeState& state) : apvts (state) {}

    void paint (juce::Graphics&) override;
    void setLive (float level)
    {
        live = level;
        repaint();
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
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

    DrumRoomAudioProcessor& proc;
    DrumLook look;
    TailView tail;
    std::array<juce::TextButton, 3> modeButtons;
    std::array<std::unique_ptr<KnobComponent>, 9> knobs;
    float liveLevel = 0.0f;

    // Must be declared last: its callback touches the buttons and knobs above.
    juce::ParameterAttachment modeAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumRoomAudioProcessorEditor)
};
