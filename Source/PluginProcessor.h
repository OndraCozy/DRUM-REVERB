#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/DrumReverb.h"

class DrumRoomAudioProcessor : public juce::AudioProcessor
{
public:
    DrumRoomAudioProcessor();
    ~DrumRoomAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DrumRoom"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 15.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Room geometry, kit and microphone settings as currently set by the parameters.
    // Safe to call from the audio thread and from the editor.
    dr::RoomParams getRoomParams() const;

    juce::AudioProcessorValueTreeState apvts;

    // Peak of the wet signal in the last block (read by the editor for live display).
    std::atomic<float> wetLevel { 0.0f };

    // Meters for the editor: output peak (linear) and bus compressor gain reduction (dB).
    std::atomic<float> outLevel { 0.0f };
    std::atomic<float> grDb { 0.0f };

private:
    dr::DrumReverb::Params readParams() const;

    dr::DrumReverb reverb;

    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pDecay = nullptr;
    std::atomic<float>* pPredelay = nullptr;
    std::atomic<float>* pDamping = nullptr;
    std::atomic<float>* pLowCut = nullptr;
    std::atomic<float>* pHighCut = nullptr;
    std::atomic<float>* pDuck = nullptr;
    std::atomic<float>* pGate = nullptr;
    std::atomic<float>* pDirect = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOutGain = nullptr;

    std::atomic<float>* pCompOn = nullptr;
    std::atomic<float>* pCompThresh = nullptr;
    std::atomic<float>* pCompRatio = nullptr;
    std::atomic<float>* pCompAttack = nullptr;
    std::atomic<float>* pCompRelease = nullptr;
    std::atomic<float>* pCompMakeup = nullptr;
    std::atomic<float>* pCompMix = nullptr;
    std::atomic<float>* pCompHpf = nullptr;
    std::atomic<float>* pCompToRoom = nullptr;

    std::atomic<float>* pRoomW = nullptr;
    std::atomic<float>* pRoomD = nullptr;
    std::atomic<float>* pRoomH = nullptr;
    std::atomic<float>* pAbsorb = nullptr;
    std::atomic<float>* pSrcX = nullptr;
    std::atomic<float>* pSrcY = nullptr;
    std::atomic<float>* pMicAx = nullptr;
    std::atomic<float>* pMicAy = nullptr;
    std::atomic<float>* pMicAang = nullptr;
    std::atomic<float>* pMicBx = nullptr;
    std::atomic<float>* pMicBy = nullptr;
    std::atomic<float>* pMicBang = nullptr;
    std::atomic<float>* pPatA = nullptr;
    std::atomic<float>* pPatB = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumRoomAudioProcessor)
};
