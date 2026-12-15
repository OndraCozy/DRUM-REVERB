#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

DrumRoomAudioProcessor::DrumRoomAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pMode = apvts.getRawParameterValue ("mode");
    pDecay = apvts.getRawParameterValue ("decay");
    pPredelay = apvts.getRawParameterValue ("predelay");
    pDamping = apvts.getRawParameterValue ("damping");
    pLowCut = apvts.getRawParameterValue ("lowcut");
    pHighCut = apvts.getRawParameterValue ("highcut");
    pDuck = apvts.getRawParameterValue ("duck");
    pGate = apvts.getRawParameterValue ("gate");
    pDirect = apvts.getRawParameterValue ("direct");
    pMix = apvts.getRawParameterValue ("mix");
    pOutGain = apvts.getRawParameterValue ("outGain");

    pCompOn = apvts.getRawParameterValue ("compOn");
    pCompThresh = apvts.getRawParameterValue ("compThresh");
    pCompRatio = apvts.getRawParameterValue ("compRatio");
    pCompAttack = apvts.getRawParameterValue ("compAttack");
    pCompRelease = apvts.getRawParameterValue ("compRelease");
    pCompMakeup = apvts.getRawParameterValue ("compMakeup");
    pCompMix = apvts.getRawParameterValue ("compMix");
    pCompHpf = apvts.getRawParameterValue ("compHpf");
    pCompToRoom = apvts.getRawParameterValue ("compToRoom");

    pRoomW = apvts.getRawParameterValue ("roomW");
    pRoomD = apvts.getRawParameterValue ("roomD");
    pRoomH = apvts.getRawParameterValue ("roomH");
    pAbsorb = apvts.getRawParameterValue ("absorb");
    pSrcX = apvts.getRawParameterValue ("srcX");
    pSrcY = apvts.getRawParameterValue ("srcY");
    pMicAx = apvts.getRawParameterValue ("micAx");
    pMicAy = apvts.getRawParameterValue ("micAy");
    pMicAang = apvts.getRawParameterValue ("micAang");
    pMicBx = apvts.getRawParameterValue ("micBx");
    pMicBy = apvts.getRawParameterValue ("micBy");
    pMicBang = apvts.getRawParameterValue ("micBang");
    pPatA = apvts.getRawParameterValue ("patA");
    pPatB = apvts.getRawParameterValue ("patB");
}

juce::AudioProcessorValueTreeState::ParameterLayout DrumRoomAudioProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    using ID = juce::ParameterID;

    const juce::StringArray patterns { "Omni", "Wide cardioid", "Cardioid", "Hypercardioid", "Figure-8" };

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        ID { "mode", 1 }, "Mode", juce::StringArray { "Room", "Plate", "Gated" }, 0));

    // room
    layout.add (std::make_unique<F> (ID { "roomW", 1 }, "Room Width", R (3.0f, 60.0f, 0.1f, 0.5f), 8.0f));
    layout.add (std::make_unique<F> (ID { "roomD", 1 }, "Room Depth", R (3.0f, 40.0f, 0.1f, 0.5f), 6.0f));
    layout.add (std::make_unique<F> (ID { "roomH", 1 }, "Room Height", R (2.2f, 25.0f, 0.1f, 0.5f), 3.5f));
    layout.add (std::make_unique<F> (ID { "absorb", 1 }, "Absorption", R (2.0f, 90.0f, 0.1f), 25.0f));

    // kit and microphones (positions are fractions of the room, angles in degrees)
    layout.add (std::make_unique<F> (ID { "srcX", 1 }, "Kit X", R (0.0f, 1.0f, 0.001f), 0.5f));
    layout.add (std::make_unique<F> (ID { "srcY", 1 }, "Kit Y", R (0.0f, 1.0f, 0.001f), 0.3f));
    layout.add (std::make_unique<F> (ID { "micAx", 1 }, "Mic A X", R (0.0f, 1.0f, 0.001f), 0.25f));
    layout.add (std::make_unique<F> (ID { "micAy", 1 }, "Mic A Y", R (0.0f, 1.0f, 0.001f), 0.72f));
    layout.add (std::make_unique<F> (ID { "micAang", 1 }, "Mic A Angle", R (-180.0f, 180.0f, 0.1f), -25.0f));
    layout.add (std::make_unique<F> (ID { "micBx", 1 }, "Mic B X", R (0.0f, 1.0f, 0.001f), 0.75f));
    layout.add (std::make_unique<F> (ID { "micBy", 1 }, "Mic B Y", R (0.0f, 1.0f, 0.001f), 0.72f));
    layout.add (std::make_unique<F> (ID { "micBang", 1 }, "Mic B Angle", R (-180.0f, 180.0f, 0.1f), 25.0f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (ID { "patA", 1 }, "Mic A Pattern", patterns, 2));
    layout.add (std::make_unique<juce::AudioParameterChoice> (ID { "patB", 1 }, "Mic B Pattern", patterns, 2));

    // tail and dynamics
    layout.add (std::make_unique<F> (ID { "predelay", 1 }, "Pre-delay", R (0.0f, 200.0f, 0.1f, 0.5f), 12.0f));
    layout.add (std::make_unique<F> (ID { "decay", 1 }, "Decay", R (0.25f, 3.0f, 0.01f, 0.6f), 1.0f));
    layout.add (std::make_unique<F> (ID { "damping", 1 }, "Damping", R (0.0f, 100.0f, 0.1f), 50.0f));
    layout.add (std::make_unique<F> (ID { "lowcut", 1 }, "Low Cut", R (20.0f, 600.0f, 1.0f, 0.45f), 100.0f));
    layout.add (std::make_unique<F> (ID { "highcut", 1 }, "High Cut", R (2000.0f, 20000.0f, 1.0f, 0.45f), 12000.0f));
    layout.add (std::make_unique<F> (ID { "duck", 1 }, "Duck", R (0.0f, 100.0f, 0.1f), 40.0f));
    layout.add (std::make_unique<F> (ID { "gate", 1 }, "Gate", R (50.0f, 1000.0f, 1.0f, 0.5f), 250.0f));
    layout.add (std::make_unique<F> (ID { "direct", 1 }, "Direct", R (0.0f, 100.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<F> (ID { "mix", 1 }, "Mix", R (0.0f, 100.0f, 0.1f), 25.0f));
    layout.add (std::make_unique<F> (ID { "outGain", 1 }, "Output", R (-24.0f, 12.0f, 0.1f), 0.0f));

    // bus compressor (acts on the direct signal, the room hears the raw kit unless "Comp to Room" is on)
    layout.add (std::make_unique<juce::AudioParameterBool> (ID { "compOn", 1 }, "Comp On", false));
    layout.add (std::make_unique<F> (ID { "compThresh", 1 }, "Comp Threshold", R (-40.0f, 0.0f, 0.1f), -14.0f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        ID { "compRatio", 1 }, "Comp Ratio", juce::StringArray { "1.5:1", "2:1", "4:1", "10:1" }, 2));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        ID { "compAttack", 1 }, "Comp Attack",
        juce::StringArray { "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms" }, 3));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        ID { "compRelease", 1 }, "Comp Release",
        juce::StringArray { "0.1 s", "0.3 s", "0.6 s", "1.2 s", "Auto" }, 1));
    layout.add (std::make_unique<F> (ID { "compMakeup", 1 }, "Comp Makeup", R (0.0f, 24.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<F> (ID { "compMix", 1 }, "Comp Mix", R (0.0f, 100.0f, 0.1f), 100.0f));
    layout.add (std::make_unique<F> (ID { "compHpf", 1 }, "Comp SC HPF", R (20.0f, 300.0f, 1.0f, 0.5f), 60.0f));
    layout.add (std::make_unique<juce::AudioParameterBool> (ID { "compToRoom", 1 }, "Comp To Room", false));

    return layout;
}

dr::RoomParams DrumRoomAudioProcessor::getRoomParams() const
{
    dr::RoomParams r;
    r.W = pRoomW->load();
    r.D = pRoomD->load();
    r.H = pRoomH->load();
    r.absorb = pAbsorb->load();
    r.srcX = pSrcX->load();
    r.srcY = pSrcY->load();
    r.micX[0] = pMicAx->load();
    r.micY[0] = pMicAy->load();
    r.micAng[0] = pMicAang->load();
    r.micX[1] = pMicBx->load();
    r.micY[1] = pMicBy->load();
    r.micAng[1] = pMicBang->load();
    r.pat[0] = (int) std::lround (pPatA->load());
    r.pat[1] = (int) std::lround (pPatB->load());
    return r;
}

dr::DrumReverb::Params DrumRoomAudioProcessor::readParams() const
{
    dr::DrumReverb::Params p;
    p.mode = (int) std::lround (pMode->load());
    p.decayScale = pDecay->load();
    p.predelayMs = pPredelay->load();
    p.damping = pDamping->load();
    p.lowCut = pLowCut->load();
    p.highCut = pHighCut->load();
    p.duck = pDuck->load();
    p.gateMs = pGate->load();
    p.direct = pDirect->load();
    p.mix = pMix->load();
    p.outGainDb = pOutGain->load();
    p.compToRoom = pCompToRoom->load() > 0.5f;

    p.comp.on = pCompOn->load() > 0.5f;
    p.comp.thresholdDb = pCompThresh->load();
    p.comp.ratioIdx = (int) std::lround (pCompRatio->load());
    p.comp.attackIdx = (int) std::lround (pCompAttack->load());
    p.comp.releaseIdx = (int) std::lround (pCompRelease->load());
    p.comp.makeupDb = pCompMakeup->load();
    p.comp.mix = pCompMix->load();
    p.comp.scHpfHz = pCompHpf->load();

    p.room = getRoomParams();
    return p;
}

void DrumRoomAudioProcessor::prepareToPlay (double sampleRate, int)
{
    reverb.setParams (readParams());
    reverb.prepare (sampleRate);
}

bool DrumRoomAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DrumRoomAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (buffer.getNumChannels() < 2)
        return;

    reverb.setParams (readParams());
    reverb.process (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples);
    wetLevel.store (reverb.getWetPeak());
    outLevel.store (reverb.getOutPeak());
    grDb.store (reverb.getGainReductionDb());
}

juce::AudioProcessorEditor* DrumRoomAudioProcessor::createEditor()
{
    return new DrumRoomAudioProcessorEditor (*this);
}

void DrumRoomAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void DrumRoomAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrumRoomAudioProcessor();
}
