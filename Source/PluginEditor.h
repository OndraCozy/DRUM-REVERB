#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "Room3DView.h"
#include "Theme.h"

// Custom look for knobs, faders, buttons and combo boxes.
class DrumLook : public juce::LookAndFeel_V4
{
public:
    DrumLook();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    int getSliderThumbRadius (juce::Slider&) override { return 9; }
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

// One labelled vertical fader attached to a parameter.
class FaderComponent : public juce::Component
{
public:
    FaderComponent (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                    const juce::String& title, const juce::String& suffix, int decimals);

    void resized() override;

private:
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Gain reduction (horizontal, dB) or output level (vertical, linear peak) meter.
class MeterBar : public juce::Component
{
public:
    enum class Kind
    {
        gainReduction,
        level
    };

    explicit MeterBar (Kind k) : kind (k) {}

    void setValue (float v)
    {
        value = v;
        repaint();
    }
    void paint (juce::Graphics&) override;

private:
    Kind kind;
    float value = 0.0f;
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
    void updateCompEnabled();
    void applyPreset (int index);

    DrumRoomAudioProcessor& proc;
    DrumLook look;
    Room3DView room3d;
    ReflectionView reflView;

    std::array<juce::TextButton, 3> modeButtons;
    juce::ComboBox presetBox;

    // room panel
    juce::ComboBox patBoxA, patBoxB;
    juce::Label patLabelA, patLabelB;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> patAttA, patAttB;

    // bus compressor panel
    juce::TextButton compOnButton { "ON" }, compRoomButton { "TO ROOM" };
    juce::ComboBox ratioBox, attackBox, releaseBox;
    juce::Label ratioLabel, attackLabel, releaseLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> compOnAtt, compRoomAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ratioAtt, attackAtt, releaseAtt;
    MeterBar grMeter { MeterBar::Kind::gainReduction };

    // knobs: 0-3 room, 4-10 reverb, 11-14 compressor
    std::array<std::unique_ptr<KnobComponent>, 15> knobs;
    // faders: direct, mix, output
    std::array<std::unique_ptr<FaderComponent>, 3> faders;
    MeterBar outMeter { MeterBar::Kind::level };

    juce::Rectangle<int> panelRoom, panelReverb, panelComp, panelLevels;
    float liveLevel = 0.0f, grShown = 0.0f, outShown = 0.0f;
    bool compWasOn = false;

    // Must be declared last: its callback touches the buttons and knobs above.
    juce::ParameterAttachment modeAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumRoomAudioProcessorEditor)
};
