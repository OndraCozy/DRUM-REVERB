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
    pSize = apvts.getRawParameterValue ("size");
    pPredelay = apvts.getRawParameterValue ("predelay");
    pDamping = apvts.getRawParameterValue ("damping");
    pLowCut = apvts.getRawParameterValue ("lowcut");
    pHighCut = apvts.getRawParameterValue ("highcut");
    pDuck = apvts.getRawParameterValue ("duck");
    pGate = apvts.getRawParameterValue ("gate");
    pMix = apvts.getRawParameterValue ("mix");
}

juce::AudioProcessorValueTreeState::ParameterLayout DrumRoomAudioProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    using ID = juce::ParameterID;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        ID { "mode", 1 }, "Mode", juce::StringArray { "Room", "Plate", "Gated" }, 0));

    layout.add (std::make_unique<F> (ID { "predelay", 1 }, "Pre-delay", R (0.0f, 200.0f, 0.1f, 0.5f), 12.0f));
    layout.add (std::make_unique<F> (ID { "decay", 1 }, "Decay", R (0.1f, 8.0f, 0.01f, 0.45f), 1.4f));
    layout.add (std::make_unique<F> (ID { "size", 1 }, "Size", R (0.5f, 2.0f, 0.01f), 1.0f));
    layout.add (std::make_unique<F> (ID { "damping", 1 }, "Damping", R (0.0f, 100.0f, 0.1f), 50.0f));
    layout.add (std::make_unique<F> (ID { "lowcut", 1 }, "Low Cut", R (20.0f, 600.0f, 1.0f, 0.45f), 100.0f));
    layout.add (std::make_unique<F> (ID { "highcut", 1 }, "High Cut", R (2000.0f, 20000.0f, 1.0f, 0.45f), 12000.0f));
    layout.add (std::make_unique<F> (ID { "duck", 1 }, "Duck", R (0.0f, 100.0f, 0.1f), 40.0f));
    layout.add (std::make_unique<F> (ID { "gate", 1 }, "Gate", R (50.0f, 1000.0f, 1.0f, 0.5f), 250.0f));
    layout.add (std::make_unique<F> (ID { "mix", 1 }, "Mix", R (0.0f, 100.0f, 0.1f), 25.0f));

    return layout;
}

dr::DrumReverb::Params DrumRoomAudioProcessor::readParams() const
{
    dr::DrumReverb::Params p;
    p.mode = (int) std::lround (pMode->load());
    p.decay = pDecay->load();
    p.size = pSize->load();
    p.predelayMs = pPredelay->load();
    p.damping = pDamping->load();
    p.lowCut = pLowCut->load();
    p.highCut = pHighCut->load();
    p.duck = pDuck->load();
    p.gateMs = pGate->load();
    p.mix = pMix->load();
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
