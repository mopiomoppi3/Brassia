#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
BrassiaAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "breath", 1 }, "Breath",
        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.7f));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "brassiness", 1 }, "Brassiness",
        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.6f));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "tightness", 1 }, "Tightness",
        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.8f));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "noise", 1 }, "Breath Noise",
        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.3f));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "vibAmount", 1 }, "Vibrato",
        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.25f));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "vibRate", 1 }, "Vibrato Rate",
        NormalisableRange<float> (3.0f, 8.0f, 0.1f), 5.5f));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "master", 1 }, "Master",
        NormalisableRange<float> (0.0f, 1.2f, 0.01f), 0.8f));

    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { "articulation", 1 }, "Articulation",
        StringArray { "Sustain", "Stab" }, 0));

    return { params.begin(), params.end() };
}

//==============================================================================
BrassiaAudioProcessor::BrassiaAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
    breathParam       = apvts.getRawParameterValue ("breath");
    brassinessParam   = apvts.getRawParameterValue ("brassiness");
    tightnessParam    = apvts.getRawParameterValue ("tightness");
    noiseParam        = apvts.getRawParameterValue ("noise");
    vibAmountParam    = apvts.getRawParameterValue ("vibAmount");
    vibRateParam      = apvts.getRawParameterValue ("vibRate");
    masterParam       = apvts.getRawParameterValue ("master");
    articulationParam = apvts.getRawParameterValue ("articulation");
}

BrassiaAudioProcessor::~BrassiaAudioProcessor() = default;

//==============================================================================
void BrassiaAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

void BrassiaAudioProcessor::releaseResources() {}

bool BrassiaAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

//==============================================================================
void BrassiaAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                     juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    buffer.clear();

    BrassEngine::Parameters p;
    p.breath     = breathParam->load();
    p.brassiness = brassinessParam->load();
    p.tightness  = tightnessParam->load();
    p.noise      = noiseParam->load();
    p.vibAmount  = vibAmountParam->load();
    p.vibRate    = vibRateParam->load();
    p.master     = masterParam->load();
    p.stab       = articulationParam->load() > 0.5f;
    engine.setParameters (p);

    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();

        if (msg.isNoteOn())
            engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff())
            engine.noteOff (msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            engine.allNotesOff();
        else if (msg.isPitchWheel())
            engine.setPitchBendSemitones (
                static_cast<float> (msg.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
        else if (msg.isController() && msg.getControllerNumber() == 1)
            engine.setModWheel (static_cast<float> (msg.getControllerValue()) / 127.0f);
    }

    engine.render (buffer, buffer.getNumSamples());
}

//==============================================================================
juce::AudioProcessorEditor* BrassiaAudioProcessor::createEditor()
{
    return new BrassiaAudioProcessorEditor (*this);
}

void BrassiaAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BrassiaAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BrassiaAudioProcessor();
}
