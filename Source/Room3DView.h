#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/Scene3D.h"
#include "PluginProcessor.h"
#include "Theme.h"

// 3D view of the room with a drum kit and two microphones.
//   - drag the kit or a microphone to move it on the floor / at its stand height
//   - drag the ring in front of a microphone to aim it
//   - drag empty space to orbit the camera, mouse wheel to zoom
class Room3DView : public juce::Component
{
public:
    explicit Room3DView (DrumRoomAudioProcessor& p) : proc (p) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    dr3d::Camera makeCamera (const dr::RoomParams&) const;
    int hitTest (const dr3d::Camera&, const dr::RoomParams&, juce::Point<float>) const;
    void setParam (const char* id, float value);
    void endGestures();

    DrumRoomAudioProcessor& proc;
    float yaw = 0.45f, pitch = 0.52f, zoom = 1.0f;
    int dragTarget = 0;  // 0 camera, 1 kit, 2 mic A, 3 mic B, 4 aim A, 5 aim B
    bool dragging = false;
    juce::Point<float> lastMouse;
    float grabDX = 0.0f, grabDY = 0.0f;
};
